// Package prec undoes "prec", the step before the compression in some FreeArc archives. Whoever packed the game ran the free program Precomp
// (Christian Schneider) over it: it unpacks the zlib streams in the files, so that they pack better, and notes how to make each again.
//
// Homeport's own, for go-unarc (GPL version 2 as that). Written from what such streams hold, not from another program's code:
//
//	"PCF", version 0 4 2, a byte 0 (nothing packed in between), the name of a file, 0
//	then until the end:
//	  0, a length of 8 bytes, that many bytes as they were
//	  a byte: 1 for zlib, 2 when there are corrections, 128 for parts within it, and the level from its third bit on; 255; a byte: the window, 0 for 256 bytes to 7 for 32 KB, and the memory
//	  level; the two bytes that a zlib stream starts with, the second one higher by 1; with corrections their length and, for each, a place (4 bytes) and the byte there;
//	  the length of the packed stream and of the plain one (4 bytes each); the plain one, or with parts within it their length (8 bytes) and,
//	  in place of the plain one, parts as here from which it is made
//
// All numbers have their highest byte first. Precomp knows other kinds (pictures, sound). None was seen in such an archive, so none is guessed at.
package prec

/*
#cgo CFLAGS: -O2 -w -DHAVE_UNISTD_H -Dfdopen=fdopen
#include <stdlib.h>
#include "zlib.h"

static z_stream *prec_new(int level, int window, int memory) {
	z_stream *z = calloc(1, sizeof *z);
	if (z && deflateInit2(z, level, Z_DEFLATED, -window, memory, Z_DEFAULT_STRATEGY) != Z_OK) { free(z); z = NULL; }
	return z;
}
static int prec_step(z_stream *z, void *in, unsigned size, void *out, unsigned room, int last, unsigned *left, unsigned *made) {
	z->next_in = in; z->avail_in = size; z->next_out = out; z->avail_out = room;
	int code = deflate(z, last ? Z_FINISH : Z_NO_FLUSH);
	*left = z->avail_in; *made = room - z->avail_out;
	z->next_in = z->next_out = NULL;
	return code;
}
static void prec_end(z_stream *z) { deflateEnd(z); free(z); }
*/
import "C"

import (
	"bufio"
	"encoding/binary"
	"errors"
	"fmt"
	"io"
	"unsafe"

	"github.com/n0madic/go-unarc/internal/method"
)

const (
	chunk          = 256 << 10
	mostCorrection = 64 << 20
	deepest        = 16
)

func init() { method.Register(Parse) }

type codec struct{}

func (codec) DecompressionMem() uint64 { return 4 << 20 }

// Parse accepts "prec" without parameters.
func Parse(params []string, _ *method.Env) (method.Codec, bool) {
	return codec{}, params[0] == "prec" && len(params) == 1
}

func bad(format string, args ...any) error {
	return fmt.Errorf("%w: prec: %s", method.ErrBadData, fmt.Sprintf(format, args...))
}

// short says that a stream ends too early; any other error stays as it is.
func short(err error) error {
	if errors.Is(err, io.EOF) || errors.Is(err, io.ErrUnexpectedEOF) {
		return bad("it ends too early")
	}
	return err
}

func (codec) Decode(dst io.Writer, from io.Reader) error {
	src := bufio.NewReaderSize(struct{ io.Reader }{from}, chunk)
	var head [7]byte
	if _, err := io.ReadFull(src, head[:]); err != nil {
		return short(err)
	}
	if string(head[:3]) != "PCF" {
		return bad("no such stream")
	}
	if head[3] != 0 || head[4] != 4 || head[5] != 2 || head[6] != 0 {
		return fmt.Errorf("%w: prec %d.%d.%d with %d", method.ErrUnsupportedMethod, head[3], head[4], head[5], head[6])
	}
	for n := 0; ; n++ {
		c, err := src.ReadByte()
		if err != nil {
			return short(err)
		}
		if c == 0 {
			break
		}
		if n == 1024 {
			return bad("a name without an end")
		}
	}
	return parts(dst, src, make([]byte, chunk), 0)
}

// parts writes what comes until the end of src.
func parts(dst io.Writer, src *bufio.Reader, buf []byte, depth int) error {
	for {
		kind, err := src.ReadByte()
		if errors.Is(err, io.EOF) {
			return nil
		}
		if err != nil {
			return err
		}
		if kind != 0 {
			if err := again(dst, src, kind, buf, depth); err != nil {
				return err
			}
			continue
		}
		length, err := long(src)
		if err != nil {
			return err
		}
		if err := same(dst, src, length, buf); err != nil {
			return err
		}
	}
}

func long(src io.Reader) (int64, error) {
	var b [8]byte
	if _, err := io.ReadFull(src, b[:]); err != nil {
		return 0, short(err)
	}
	if n := binary.BigEndian.Uint64(b[:]); n < 1<<62 {
		return int64(n), nil
	}
	return 0, bad("a length that cannot be right")
}

func same(dst io.Writer, src io.Reader, length int64, buf []byte) error {
	n, err := io.CopyBuffer(struct{ io.Writer }{dst}, io.LimitReader(src, length), buf)
	if err == nil && n != length {
		err = bad("it ends too early")
	}
	return err
}

// packer packs what is written to it. A stream may have been longer or shorter than ours: only `packed` bytes of it are wanted, and the
// corrections make them right.
type packer struct {
	dst          io.Writer
	z            *C.z_stream
	out, fixes   []byte
	done, packed int64
	plain        int64 // still to come
}

func (p *packer) Write(in []byte) (int, error) {
	if int64(len(in)) > p.plain {
		return 0, bad("a stream with too much in it")
	}
	p.plain -= int64(len(in))
	for rest := in; len(rest) > 0; {
		take := rest[:min(len(rest), chunk)]
		if err := p.step(take, 0); err != nil {
			return 0, err
		}
		rest = rest[len(take):]
	}
	return len(in), nil
}

func (p *packer) step(in []byte, last C.int) error {
	for {
		var from unsafe.Pointer
		if len(in) > 0 {
			from = unsafe.Pointer(&in[0])
		}
		var left, made C.uint
		code := C.prec_step(p.z, from, C.uint(len(in)), unsafe.Pointer(&p.out[0]), C.uint(len(p.out)), last, &left, &made)
		if code != C.Z_OK && code != C.Z_STREAM_END && code != C.Z_BUF_ERROR {
			return fmt.Errorf("prec: zlib says %d", int(code))
		}
		in = in[len(in)-int(left):]
		if err := p.put(p.out[:min(int64(made), p.packed-p.done)]); err != nil {
			return err
		}
		if code == C.Z_STREAM_END || last == 0 && len(in) == 0 && int(made) < len(p.out) {
			return nil
		}
	}
}

func (p *packer) put(part []byte) error {
	end := p.done + int64(len(part))
	for len(p.fixes) > 0 {
		at := int64(binary.BigEndian.Uint32(p.fixes))
		if at < p.done {
			return bad("corrections in no order")
		}
		if at >= end {
			break
		}
		part[at-p.done] = p.fixes[4]
		p.fixes = p.fixes[5:]
	}
	p.done = end
	if len(part) == 0 {
		return nil
	}
	_, err := p.dst.Write(part)
	return err
}

// again packs one stream as it was packed.
func again(dst io.Writer, src *bufio.Reader, kind byte, buf []byte, depth int) error {
	var head [4]byte // 255, window and memory, the start of the zlib stream
	if _, err := io.ReadFull(src, head[:]); err != nil {
		return short(err)
	}
	level, window, memory := int(kind>>2&15), int(head[1]>>4)+8, int(head[1]&15)
	if kind&0x40 != 0 || kind&1 == 0 || head[0] != 255 {
		return fmt.Errorf("%w: prec with a part of kind %d %d %d", method.ErrUnsupportedMethod, kind, head[0], head[1])
	}
	if level < 1 || level > 9 || window > 15 || memory < 1 || memory > 9 {
		return bad("level %d with a window of %d and memory %d", level, window, memory)
	}
	head[3]--
	if head[2]&15 != 8 || binary.BigEndian.Uint16(head[2:])%31 != 0 {
		return bad("no start of a zlib stream")
	}
	p := &packer{dst: dst, out: make([]byte, chunk)}
	if kind&2 != 0 {
		var size [4]byte
		if _, err := io.ReadFull(src, size[:]); err != nil {
			return short(err)
		}
		n := binary.BigEndian.Uint32(size[:])
		if n%5 != 0 || n > mostCorrection {
			return bad("%d bytes of corrections", n)
		}
		p.fixes = make([]byte, n)
		if _, err := io.ReadFull(src, p.fixes); err != nil {
			return short(err)
		}
	}
	var sizes [8]byte
	if _, err := io.ReadFull(src, sizes[:]); err != nil {
		return short(err)
	}
	p.packed, p.plain = int64(binary.BigEndian.Uint32(sizes[:4])), int64(binary.BigEndian.Uint32(sizes[4:]))
	if _, err := dst.Write(head[2:4]); err != nil {
		return err
	}
	// zlib always took 512 bytes when it was asked for 256; now it refuses that for a stream without a head.
	if p.z = C.prec_new(C.int(level), C.int(max(window, 9)), C.int(memory)); p.z == nil {
		return errors.New("prec: out of memory")
	}
	defer C.prec_end(p.z)
	if kind&128 == 0 {
		if err := same(p, src, p.plain, buf); err != nil {
			return err
		}
	} else {
		length, err := long(src)
		if err != nil {
			return err
		}
		if depth == deepest {
			return bad("too many streams within one another")
		}
		within := &io.LimitedReader{R: src, N: length}
		if err := parts(p, bufio.NewReader(within), make([]byte, chunk), depth+1); err != nil {
			return err
		}
		if within.N != 0 || p.plain != 0 {
			return bad("parts that do not make up a stream")
		}
	}
	if err := p.step(nil, 1); err != nil {
		return err
	}
	if p.done != p.packed {
		return bad("a stream of %d bytes became %d", p.packed, p.done)
	}
	if len(p.fixes) > 0 {
		return bad("corrections behind the end")
	}
	return nil
}
