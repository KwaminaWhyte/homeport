import os, sys, collections
_here = os.path.dirname(os.path.abspath(__file__))
for _packages in (os.path.join(_here, '..', '..', 'packages'),):
    if os.path.isdir(_packages) and _packages not in sys.path:
        sys.path.insert(0, _packages)
import dnfile

class TypeInfo:
    __slots__=('kind','size','hfa_elem','hfa_count','name','align')
    def __init__(self,kind,size=8,hfa_elem=None,hfa_count=0,name='',align=None):
        self.align=align or min(max(size,1),8)  # of a struct: that of its widest field
        self.kind=kind; self.size=size; self.hfa_elem=hfa_elem; self.hfa_count=hfa_count; self.name=name
    def __repr__(self): return f'Ti({self.kind},{self.size},{self.hfa_elem},{self.hfa_count},{self.name})'

PRIM={
 0x01:('void',0),0x02:('i',1),0x03:('u',2),0x04:('i',1),0x05:('u',1),0x06:('i',2),0x07:('u',2),
 0x08:('i',4),0x09:('u',4),0x0a:('i',8),0x0b:('u',8),0x0c:('r4',4),0x0d:('r8',8),
 0x0e:('i',8),0x16:('i',8),0x18:('i',8),0x19:('i',8),0x1c:('i',8),
}

class Reader:
    def __init__(self,b): self.b=b; self.p=0
    def u8(self): v=self.b[self.p]; self.p+=1; return v
    def cuint(self):
        b0=self.b[self.p]; self.p+=1
        if b0&0x80==0: return b0
        if b0&0xC0==0x80:
            v=((b0&0x3f)<<8)|self.b[self.p]; self.p+=1; return v
        v=((b0&0x1f)<<24)|(self.b[self.p]<<16)|(self.b[self.p+1]<<8)|self.b[self.p+2]; self.p+=3; return v

def parse_type(r, asm, ctx, depth=0):
    b=r.b; p=r.p
    # skip mods
    while p<len(b) and b[p] in (0x1f,0x20,0x45,0x41):
        r.p+=1; r.cuint() if b[p] in (0x1f,0x20) else None; p=r.p
    if r.p>=len(b): raise ValueError('eof')
    t=r.u8()
    if t in PRIM:
        k,s=PRIM[t]
        return TypeInfo(k,s)
    if t in (0x13,0x1e):
        r.cuint()
        return TypeInfo('i',8)
    if t==0x0f: # PTR
        inner=parse_type(r,asm,ctx,depth+1); return TypeInfo('i',8)
    if t==0x10: # BYREF
        inner=parse_type(r,asm,ctx,depth+1); return TypeInfo('i',8)
    if t==0x1d: # SZARRAY
        parse_type(r,asm,ctx,depth+1); return TypeInfo('i',8)
    if t==0x14: # ARRAY
        parse_type(r,asm,ctx,depth+1); rank=r.cuint(); ns=r.cuint(); [r.cuint() for _ in range(ns)]; nl=r.cuint(); [r.cuint() for _ in range(nl)]; return TypeInfo('i',8)
    if t==0x1b: # FNPTR
        parse_method_sig(r,asm,ctx,depth+1); return TypeInfo('i',8)
    if t in (0x11,0x12):
        token=r.cuint()
        if t == 0x12:
            return TypeInfo('i',8)  # CLASS: a managed object reference
        info=ctx.type_from_token(asm,token,tag_hint='valuetype')
        if info is None: raise ValueError(f'unresolved {t:x} token {token:x}')
        return info
    if t==0x15: # GENERICINST
        base=r.u8()
        if base in (0x11,0x12):
            token=r.cuint(); n=r.cuint(); args=[parse_type(r,asm,ctx,depth+1) for _ in range(n)]
            return TypeInfo('generic', 8, name=f'generic{n}')
        raise ValueError(f'generic base {base:x}')
    raise ValueError(f'type {t:x} at {r.p-1} in {r.b[:16].hex()}')

def parse_method_sig(r,asm,ctx,depth=0):
    header=r.u8(); hasthis=bool(header&0x20); gen=(header&0x10)!=0
    if gen: r.cuint()
    n=r.cuint()
    ret=parse_type(r,asm,ctx,depth+1)
    args=[]
    if hasthis: args.append(TypeInfo('i',8,name='this'))
    for _ in range(n): args.append(parse_type(r,asm,ctx,depth+1))
    return ret,args,hasthis,gen

def named_calls(data):
    """All words of the engine that have :: in them. A name such as Type::Method is in here when it is in `data`, which is a thousand times as long."""
    words=set(); at=data.find(b'::')
    while at>=0:
        end=data.find(b'\0',at)
        if end<0: end=len(data)
        words.add(data[data.rfind(b'\0',0,at)+1:end])
        at=data.find(b'::',end)
    return b'\0'.join(sorted(words))

class Ctx:
    """The types of all DLLs in a folder. Rows are asked for the numbers that they hold (row.struct) and not for the rows that these stand
    for: for one of those the reader reads every table of its DLL, and all DLLs of a large game took a minute."""
    def __init__(self, folder):
        self.folder=folder; self.assemblies=[]; self.types={}; self.type_list=collections.defaultdict(list); self.cache={}; self.loading=set()
        for fn in sorted(os.listdir(folder)):
            if not fn.endswith('.dll'): continue
            try: pe=dnfile.dnPE(os.path.join(folder,fn),clr_lazy_load=True)  # a table is read when it is asked for: most never are
            except Exception: continue
            if not pe.net.mdtables.TypeDef: continue
            a={'file':fn,'pe':pe,'tables':pe.net.mdtables}
            self.assemblies.append(a)
            self.index_types(a)
    def index_types(self,a):
        t=a['tables']; tds=t.TypeDef.rows
        # nested map rid->enclosing rid
        nested={}
        if t.NestedClass:
            for nc in t.NestedClass.rows: nested[nc.struct.NestedClass_Index]=nc.struct.EnclosingClass_Index
        for i,td in enumerate(tds):
            ns=str(td.TypeNamespace) if td.TypeNamespace else ''
            tn=str(td.TypeName) if td.TypeName else ''
            full=(ns+'.'+tn) if ns else tn
            key=(i+1)
            obj={'asm':a,'rid':i+1,'td':td,'ns':ns,'name':tn,'full':full,'nested':nested.get(i+1)}
            a.setdefault('types',{})[key]=obj
        def full_of(o):
            if 'resolved_full' in o: return o['resolved_full']
            enc=o.get('nested')
            if enc and enc in a['types']:
                full=full_of(a['types'][enc])+'/'+o['name']
            else:
                full=o['full']
            o['resolved_full']=full
            return full
        for o in a['types'].values():
            full=full_of(o); o['full']=full
            self.type_list[full].append(o)
    def resolve_name(self,name,asm):
        lst=self.type_list.get(name)
        if not lst: return None
        for o in lst:
            if o['asm'] is asm: return o
        for o in lst:
            if os.path.splitext(o['asm']['file'])[0]==name.split('.')[0]: return o
        return lst[0]
    def type_from_token(self,asm,token,tag_hint=None):
        tag=token&3; rid=token>>2
        if tag==0: # TypeDef in same asm
            o=asm.get('types',{}).get(rid)
            if not o: return None
            return self.info_of(o)
        if tag==1:
            tr=asm['tables'].TypeRef.rows[rid-1]
            ns=str(tr.TypeNamespace) if tr.TypeNamespace else ''
            tn=str(tr.TypeName) if tr.TypeName else ''
            full=(ns+'.'+tn) if ns else tn
            o=self.resolve_name(full,asm)
            if o is None:
                # maybe nested; strip?
                return TypeInfo('i',8,name=full+'?') if tag_hint!='valuetype' else TypeInfo('struct',8,name=full+'?')
            return self.info_of(o)
        return None
    def info_of(self,o):
        key=(o['asm']['file'],o['rid'])
        if key in self.cache: return self.cache[key]
        if key in self.loading:
            return TypeInfo('i',8,name=o['full']+'(cycle)')
        self.loading.add(key)
        try: info=self.compute(o)
        finally: self.loading.discard(key)
        self.cache[key]=info; return info
    def compute(self,o):
        a=o['asm']; t=a['tables']; td=o['td']
        # enum? extends row full name System.Enum
        ext=td.struct.Extends_CodedIndex; base=(t.TypeDef,t.TypeRef,None,None)[ext&3]; rid=ext>>2
        is_enum=bool(base) and 0<rid<=len(base.rows) and str(base.rows[rid-1].TypeName)=='Enum'
        # fields range
        frows=t.Field.rows if t.Field else []
        flt=o['td'].FieldList[0] if hasattr(o['td'],'FieldList') and False else None
        start=td.struct.FieldList_Index-1
        nxt=None
        # find next TypeDef in same asm with FieldList_Index (need ordered rows)
        tds=t.TypeDef.rows
        # cache peer order
        for i2,td2 in enumerate(tds):
            if td2 is td:
                end=tds[i2+1].struct.FieldList_Index-1 if i2+1<len(tds) else len(frows)
                break
        fields=[]
        for j in range(start,min(end,len(frows))):
            f=frows[j]
            try: static=bool(f.Flags.fdStatic or f.Flags.fdLiteral)
            except Exception:
                static=bool(int(getattr(f.Flags,'value',0)) & 0x10)
            if static: continue
            fr=Reader(bytes(f.Signature.value)); hdr=fr.u8()
            if hdr!=0x06: raise ValueError(f'field sig {hdr:x}')
            ft=parse_type(fr,a,self)
            fields.append((str(f.Name),ft,j+1))
        if is_enum and fields:
            ft=fields[0][1]
            return TypeInfo(ft.kind, ft.size, name=o['full'])
        # class vs struct
        try: is_value = not bool(td.Flags.tdClass)
        except Exception: is_value = False # tdClass true means class; structs are not tdClass? actually structs have tdClass set too; Extends System.ValueType indicates
        # determine valuetype by Extends name ValueType/Enum or token hint not retained; compute layout anyway; caller uses only if valuetype token
        # class layout explicit/sequential
        explicit=False
        try: explicit=bool(td.Flags.tdExplicitLayout)
        except Exception: pass
        pack=0; declared=None
        if t.ClassLayout:
            for cl in t.ClassLayout.rows:
                if cl.struct.Parent_Index==o['rid']:
                    pack=int(cl.PackingSize) or 0; declared=int(cl.ClassSize) or 0; break
        # field explicit offsets
        offsets={}
        if explicit and t.FieldLayout:
            for fl in t.FieldLayout.rows:
                offsets[fl.struct.Field_CodedIndex]=int(fl.Offset)
        off=0; maxalign=1; hfa_elem=None; hfa_count=0; hfa_ok=True; layout=[]
        for name,ft,rid in fields:
            align=min(ft.align, pack or 8)
            if explicit and rid in offsets:
                foff=offsets[rid]
            else:
                off=(off+align-1)//align*align
                foff=off
            size=ft.size
            layout.append((name,foff,ft))
            off=max(off,foff+size)
            maxalign=max(maxalign,align)
            if ft.kind in ('r4','r8') and hfa_elem in (None,ft.kind) and foff==hfa_count*size:  # one beside the other, and none over another
                hfa_elem=ft.kind; hfa_count+=1
            else:
                hfa_ok=False
        if declared: size=declared
        else:
            size=(off+maxalign-1)//maxalign*maxalign if maxalign>1 else off
            if size==0: size=1
        if hfa_ok and hfa_elem and 1<=hfa_count<=4 and size<=16:
            return TypeInfo('struct',size,hfa_elem,hfa_count,o['full'],maxalign)
        return TypeInfo('struct',size,None,0,o['full'],maxalign)

def main():
    folder=sys.argv[1]; engine=sys.argv[2]
    data=named_calls(open(engine,'rb').read())
    ctx=Ctx(folder)
    calls=[]; errors=[]; counts=collections.Counter()
    for a in ctx.assemblies:
        t=a['tables']; mds=t.MethodDef.rows if t.MethodDef else []; tds=t.TypeDef.rows if t.TypeDef else []
        if not tds or not mds: continue
        for i,td in enumerate(tds):
            start=td.struct.MethodList_Index-1
            end=tds[i+1].struct.MethodList_Index-1 if i+1<len(tds) else len(mds)
            ns=str(td.TypeNamespace) if td.TypeNamespace else ''
            tn=str(td.TypeName) if td.TypeName else ''
            full=(ns+'.'+tn) if ns else tn
            for j in range(start,min(end,len(mds))):
                m=mds[j]
                if not m.struct.ImplFlags&0x1000: continue  # internal call
                name=f'{full}::{m.Name}'
                if name.encode() not in data: continue
                try:
                    sig=bytes(m.Signature.value)
                    r=Reader(sig); ret,args,hasthis,gen=parse_method_sig(r,a,ctx)
                    calls.append((name,a['file'],ret,args,hasthis,gen,sig))
                    for arg in args: counts[(arg.kind,arg.size,arg.hfa_elem,arg.hfa_count)]+=1
                    counts[('R',ret.kind,ret.size,ret.hfa_elem,ret.hfa_count)]+=1
                except Exception as e:
                    errors.append((name,str(e)))
    print('calls',len(calls),'errors',len(errors),'unique names',len(set(c[0] for c in calls)))
    print('errors sample',errors[:10])
    for k,v in counts.most_common(25): print(v,k)
    # unresolved struct names example
    un=[c for c in calls if any(a.name.endswith('?') for a in c[3]) or c[2].name.endswith('?')]
    print('unresolved calls',len(un), un[:5])
if __name__=='__main__': main()
