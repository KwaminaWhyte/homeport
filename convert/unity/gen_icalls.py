#!/usr/bin/env python3
"""Writes the per-game icalls of a 64-bit Unity Mono game: mono_icalls.c and mono_icalls.s.

    gen_icalls.py <folder with Managed DLLs> <UnityPlayer.dll> <output folder>

The engine registers its internal calls with mono_add_internal_call. The bridge answers each with a generated
stub that gathers the arm64 arguments, calls the converted engine function with Windows x64 arguments, and
returns the result in the right registers. The output is compiled into the game's libgame.dylib.
"""
import collections, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import icall_model as M

folder=sys.argv[1]; engine=sys.argv[2]; out=sys.argv[3]
os.makedirs(out, exist_ok=True)
data=M.named_calls(open(engine,'rb').read())
ctx=M.Ctx(folder)
calls=[]
for a in ctx.assemblies:
    t=a['tables']; mds=t.MethodDef.rows if t.MethodDef else []; tds=t.TypeDef.rows if t.TypeDef else []
    if not tds or not mds: continue
    for i,td in enumerate(tds):
        start=td.struct.MethodList_Index-1
        end=tds[i+1].struct.MethodList_Index-1 if i+1<len(tds) else len(mds)
        full=a['types'][i+1]['full']
        for j in range(start,min(end,len(mds))):
            m=mds[j]
            if not m.struct.ImplFlags&0x1000: continue  # internal call
            name=f'{full}::{m.Name}'
            if name.encode() not in data: continue
            r=M.Reader(bytes(m.Signature.value))
            ret,args,hasthis,gen=M.parse_method_sig(r,a,ctx)
            if gen:
                print('SKIP generic', name); continue
            calls.append((name,ret,args))
# unique names sorted
seen={}
for name,ret,args in calls:
    if name in seen:
        # conflict; keep first, warn
        if repr(seen[name][1:]) != repr((ret,args)):
            print('DUPLICATE differing', name, seen[name][1], (ret,args))
    else:
        seen[name]=(name,ret,args)
calls=sorted(seen.values(), key=lambda c:c[0])
print('generated calls', len(calls))

# Build descriptors
argdesc=[]; descs=[]; names=[]
for idx,(name,ret,args) in enumerate(calls):
    names.append(name)
    nx=nv=0; soff=[0]; ntmp=0
    dargs=[]
    def place(size, align):
        if align > 1: soff[0] = (soff[0] + align - 1) & ~(align - 1)
        at = soff[0]
        soff[0] += size
        return at
    for ti in args:
        # classify; stack arguments follow the arm64 AAPCS64 packed layout (natural alignment, not 8-byte slots)
        if ti.kind in ('i','u','ptr'):
            size=ti.size if ti.kind!='void' else 8
            if nx<8:
                dargs.append((0,0,nx,1,size,0,0)); nx+=1
            else:
                dargs.append((0,2,place(size,size),1,size,0,0))
        elif ti.kind in ('r4','r8'):
            align=4 if ti.kind=='r4' else 8
            if nv<8:
                dargs.append((1 if ti.kind=='r4' else 2,1,nv,1,ti.size,0,0)); nv+=1
            else:
                dargs.append((1 if ti.kind=='r4' else 2,2,place(align,align),1,ti.size,0,0))
        elif ti.kind=='generic':
            # treat as reference pointer
            if nx<8: dargs.append((0,0,nx,1,8,0,0)); nx+=1
            else: dargs.append((0,2,place(8,8),1,8,0,0))
        elif ti.kind=='struct':
            size=ti.size
            if ti.hfa_elem is not None:
                cnt=ti.hfa_count
                elem=0 if ti.hfa_elem=='r4' else 1
                esize=4 if elem==0 else 8
                tmp=ntmp; ntmp+=1
                if nv+cnt<=8:
                    dargs.append((4,1,nv,cnt,size,elem,tmp)); nv+=cnt
                else:
                    # HFA on stack: elements packed at natural alignment
                    at=place(cnt*esize, esize)
                    dargs.append((4,2,at,cnt,size,elem,tmp))
            elif size<=16:
                nregs=(size+7)//8
                tmp=ntmp; ntmp+=1
                if nx+nregs<=8:
                    dargs.append((3,0,nx,nregs,size,0,tmp)); nx+=nregs
                else:
                    # composite on stack: 8-byte aligned and rounded to 8 bytes
                    at=place((size+7)&~7, 8)
                    dargs.append((3,2,at,size,size,0,tmp))
            else:
                if nx<8: dargs.append((5,0,nx,1,size,0,0)); nx+=1
                else: dargs.append((5,2,place(8,8),1,size,0,0))
        else:
            raise ValueError(f'arg kind {ti}')
    # ret desc: kind 0 void,1 int,2 f32,3 f64,4 struct
    if ret.kind=='void': rd=(0,0,0,0,0)
    elif ret.kind in ('i','u','ptr'): rd=(1,0,0,ret.size,0)
    elif ret.kind=='r4': rd=(2,0,0,4,0)
    elif ret.kind=='r8': rd=(3,0,0,8,0)
    elif ret.kind=='generic': rd=(1,0,0,8,0)
    elif ret.kind=='struct':
        if ret.hfa_elem is not None:
            rd=(4,ret.hfa_count,1 if ret.hfa_elem=='r4' else 2,ret.size,0)
        else:
            rd=(4,min((ret.size+7)//8,2) if ret.size<=16 else 1,0,ret.size,0)
    else: raise ValueError(ret)
    first=len(argdesc)
    argdesc.extend(dargs)
    descs.append((rd,len(dargs),first))

# C file
with open(os.path.join(out,'mono_icalls.c'),'w') as f:
    f.write('/* Generated by gen_icalls.py. */\n')
    f.write('#include <stdint.h>\n#include <stddef.h>\n#include "runtime64.h"\n\n')
    f.write('#ifdef strcmp\n#undef strcmp\n#endif\n#ifdef memcpy\n#undef memcpy\n#endif\n#ifdef memset\n#undef memset\n#endif\n')
    f.write('extern int strcmp(const char *, const char *);\n')
    f.write('extern void *memcpy(void *, const void *, size_t);\n')
    f.write('extern void *memset(void *, int, size_t);\n')
    f.write('extern int printf(const char *, ...);\n')
    f.write('typedef struct { uint8_t kind, src, first, count, size, elem, tmp, pad; } MonoArg;\n')
    f.write('typedef struct { uint8_t kind, regs, elem, size, tmp; } MonoRet;\n')
    f.write('typedef struct { MonoRet ret; uint16_t nargs; uint8_t window_args; uint8_t hidden_ret; uint32_t arg_first; } MonoIcall;\n')
    f.write('typedef struct { uint64_t x[9]; uint64_t index; uint64_t lr; uint64_t sp; uint64_t v[8][2]; } MonoIcallFrame;\n')
    f.write('static const MonoArg args[] = {\n')
    for a in argdesc:
        f.write('{%d,%d,%d,%d,%d,%d,%d,0},'%a)
    f.write('\n};\n')
    f.write('static const MonoIcall calls[] = {\n')
    for rd,nargs,first in descs:
        # compute hidden_ret: struct ret size not in 1,2,4,8
        hidden=1 if (rd[0]==4 and rd[4]==0 and rd[3] not in (1,2,4,8)) else 0
        # window_args = nargs + hidden
        f.write('{{%d,%d,%d,%d,%d},%d,%d,%d,%d},\n'%(rd[0],rd[1],rd[2],rd[3],rd[4],nargs,nargs+hidden,hidden,first))
    f.write('};\n')
    f.write('static const char *const names[] = {\n')
    esc=lambda s: '"'+''.join(chr(b) if 32<=b<127 and b not in (34,92) else '\\%03o'%b for b in s.encode())+'"'
    f.write(',\n'.join(esc(n) for n in names))
    f.write('\n};\n')
    f.write('uint64_t kit_mono_icall_guests[%d];\n'%len(names))
    f.write('static const unsigned kit_mono_icall_count = %d;\n'%len(names))
    f.write('''
int kit_mono_icall_lookup(const char *name) {
    if (!name) return -1;
    unsigned lo=0, hi=kit_mono_icall_count;
    while (lo < hi) {
        unsigned mid=(lo+hi)/2;
        int c=strcmp(name, names[mid]);
        if (c==0) return (int)mid;
        if (c<0) hi=mid; else lo=mid+1;
    }
    return -1;
}
const char *kit_mono_icall_name(int i) { return (i>=0 && (unsigned)i<kit_mono_icall_count) ? names[i] : "?"; }
extern void *const kit_mono_icall_stubs[];
void *kit_mono_icall_stub(int i) { return (i>=0 && (unsigned)i<kit_mono_icall_count) ? kit_mono_icall_stubs[i] : 0; }

void kit_mono_icall_dispatch(uint32_t index, MonoIcallFrame *f) {
    if (index >= kit_mono_icall_count) { printf("mono: bad icall index %u\\n", index); return; }
    const MonoIcall *d=&calls[index];
    uint64_t words[40]; int nw=0;
    uint8_t tmp[24][16]; memset(tmp,0,sizeof tmp);
    int tmp_used=0;
    uint8_t retbuf[32]; memset(retbuf,0,sizeof retbuf);
    uintptr_t sret=0;
    if (d->hidden_ret) {
        if (d->ret.size > 16) { sret=(uintptr_t)f->x[8]; words[nw++]=sret; }
        else { sret=(uintptr_t)retbuf; words[nw++]=sret; }
    }
    for (int i=0;i<d->nargs;i++) {
        const MonoArg *a=&args[d->arg_first+i];
        uint64_t word=0;
        if (a->kind==0 || a->kind==5) {
            if (a->src==0) word=f->x[a->first];
            else { uint64_t v=0; memcpy(&v,(void *)(f->sp + (uint64_t)a->first), a->size<8?a->size:8); word=v; }
            words[nw++]=word;
        } else if (a->kind==1) {
            if (a->src==1) word=(uint32_t)f->v[a->first][0];
            else { uint32_t v=0; memcpy(&v,(void *)(f->sp + (uint64_t)a->first),4); word=v; }
            words[nw++]=word;
        } else if (a->kind==2) {
            if (a->src==1) word=f->v[a->first][0];
            else { uint64_t v=0; memcpy(&v,(void *)(f->sp + (uint64_t)a->first),8); word=v; }
            words[nw++]=word;
        } else if (a->kind==3 || a->kind==4) {
            uint8_t *buf=tmp[a->tmp]; uint32_t size=a->size;
            if (a->kind==3) {
                if (a->src==0) {
                    for (int r=0;r<a->count && r*8<size;r++) {
                        uint64_t w=f->x[a->first+r];
                        int n=(size-r*8<8)?(int)(size-r*8):8;
                        memcpy(buf+r*8,&w,n);
                    }
                } else { // stack bytes (already packed, a->first is the byte offset)
                    memcpy(buf,(void *)(f->sp + (uint64_t)a->first), size<16?size:16);
                }
            } else { // hfa
                if (a->src==1) {
                    int off=0;
                    for (int r=0;r<a->count;r++) {
                        uint64_t w=f->v[a->first+r][0];
                        int n=(a->elem==0)?4:8;
                        if (off+n>16) break;
                        memcpy(buf+off,&w,n); off+=n;
                    }
                } else { // stack HFA elements are packed at natural alignment
                    int off=0; int n=(a->elem==0)?4:8;
                    for (int r=0;r<a->count;r++) {
                        if (off+n>16) break;
                        memcpy(buf+off,(void *)(f->sp + (uint64_t)a->first + off),n); off+=n;
                    }
                }
            }
            if (size==1 || size==2 || size==4 || size==8) {
                uint64_t v=0; memcpy(&v,buf,size); words[nw++]=v;
            } else {
                words[nw++]=(uint64_t)(uintptr_t)buf;
                tmp_used++;
            }
        }
    }
    uint64_t guest=kit_mono_icall_guests[index];
    if (!guest) {
        printf("mono: icall %s called but not registered with an engine address\\n", names[index]);
        return;
    }
    GuestResult64 res=guest_callback64(guest, words, nw);
    memset(f->x,0,sizeof f->x[0]*4);
    memset(f->v,0,sizeof f->v[0]*4);
    if (d->ret.kind==1) { f->x[0]=res.whole; }
    else if (d->ret.kind==2) { f->v[0][0]=(uint32_t)res.number.q[0]; }
    else if (d->ret.kind==3) { f->v[0][0]=res.number.q[0]; }
    else if (d->ret.kind==4) {
        uint32_t size=d->ret.size;
        uint8_t *buf=(d->hidden_ret ? (uint8_t *)sret : (uint8_t *)&res.whole);
        if (d->ret.elem!=0 && d->hidden_ret) {
            int off=0; for (int r=0;r<d->ret.regs;r++) { int n=(d->ret.elem==1)?4:8; uint64_t w=0; if(off+n<=16) memcpy(&w,buf+off,n); f->v[r][0]=w; off+=n; }
        } else if (d->ret.elem!=0 && !d->hidden_ret) {
            uint64_t w=res.whole; int off=0; for (int r=0;r<d->ret.regs;r++) { int n=(d->ret.elem==1)?4:8; uint64_t v=0; if(off+n<=8) memcpy(&v,(uint8_t*)&w+off,n); f->v[r][0]=v; off+=n; }
        } else {
            if (!d->hidden_ret) f->x[0]=res.whole;
            else if (size<=16) { uint64_t a=0,b=0; memcpy(&a,buf,size<8?size:8); if(size>8) memcpy(&b,buf+8,size-8); f->x[0]=a; f->x[1]=b; }
            else { f->x[0]=f->x[8]; }
        }
    }
}
''')
# assembly
with open(os.path.join(out,'mono_icalls.s'),'w') as f:
    f.write('.text\n.p2align 2\n_kit_icall_common:\n')
    f.write('''  sub sp, sp, #224
  stp x0, x1, [sp, #0]
  stp x2, x3, [sp, #16]
  stp x4, x5, [sp, #32]
  stp x6, x7, [sp, #48]
  stp x8, x16, [sp, #64]
  stp x30, xzr, [sp, #80]
  add x9, sp, #224
  str x9, [sp, #88]
  stp q0, q1, [sp, #96]
  stp q2, q3, [sp, #128]
  stp q4, q5, [sp, #160]
  stp q6, q7, [sp, #192]
  mov x0, x16
  mov x1, sp
  bl _kit_mono_icall_dispatch
  ldp x0, x1, [sp, #0]
  ldp q0, q1, [sp, #96]
  ldp q2, q3, [sp, #128]
  ldr x30, [sp, #80]
  add sp, sp, #224
  ret
''')
    for i in range(len(calls)):
        f.write(f'.p2align 2\n_kit_icall_stub_{i}:\n  movz x16, #{i}\n  b _kit_icall_common\n')
    f.write('.section __DATA,__const\n.p2align 3\n.globl _kit_mono_icall_stubs\n_kit_mono_icall_stubs:\n')
    for i in range(len(calls)):
        f.write(f'  .quad _kit_icall_stub_{i}\n')
print('wrote', out)
