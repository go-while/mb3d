"""Verify the checked-in Win64 arithmetic for the pinned M3Formulas files.

The maintenance tool reads the listed .m3f files as data. NASM's ndisasm
decodes the fixed i386 instructions. Only straight-line arithmetic on named
operands is accepted. No disassembler is needed to build or run MB3D.
"""

import argparse
import hashlib
import math
import re
import subprocess
import sys
from pathlib import Path

TOOL = Path(__file__).resolve().parent
ROOT = TOOL.parent
MANIFEST = TOOL / 'stock_expressions.tsv'
OUTPUT = ROOT / 'NativeExpressions.inc'


class Reject(ValueError):
    """Outside the supported subset."""


def require(condition, reason):
    if not condition:
        raise Reject(reason)


# FillCustomVBufWithVars packs downward, beginning with 0.5 at PVar - 8.
# Entries describe logical parameter count, physical count and element type.
OPTIONS = {
    'folding': (1, 4, 'D'), 'double': (1, 1, 'D'), 'single': (1, 1, 'S'), 'integer': (1, 1, 'I'),
    '3singleangles': (3, 9, 'S'), '6singleangles': (6, 16, 'S'),
}
NUMBER = r'[+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?'


def parse(data, de):
    lines = [s.strip() for s in data.decode('latin1').split('\n') if s.strip()]
    require(lines[:1] == ['[OPTIONS]'] and lines.count('[CODE]') == 1
            and lines.count('[END]') == 1 and '[SOURCE]' not in lines, 'sections')
    start, end = lines.index('[CODE]'), lines.index('[END]')
    code = lines[start + 1:end]
    require(code and all(re.fullmatch(r'(?:[0-9a-fA-F]{2})+', s) for s in code),
            'expected pairs of hex digits on each line')
    slots, meta = {-8: 'D'}, {}
    offset, count, constants = -8, 0, None
    for i, line in enumerate(lines[1:start], 1):
        if line == '[CONSTANTS]' and constants is None:
            constants = 0
            continue
        key, sep, value = line.partition('=')
        require(sep and re.fullmatch(NUMBER, value.strip()) and math.isfinite(float(value)),
                'bad metadata value')
        fields = key.lower().split()
        if constants is not None:
            require(fields == ['double'] and constants < 32, 'unsupported constant')
            slots[constants * 8] = 'D'
            constants += 1
            continue
        require(fields and fields[0].startswith('.'), 'bad option')
        name = fields[0][1:]
        if name in ('version', 'deoption', 'descale', 'sipower', 'rstop'):
            require(len(fields) == 1 and name not in meta, 'duplicate or malformed metadata')
            if name in ('version', 'deoption'):
                require(re.fullmatch(r'-?[0-9]{1,2}', value.strip()), 'bad integer metadata')
            meta[name] = value.strip()
            continue
        require(name in OPTIONS and len(fields) > 1, 'unsupported option')
        # Folding is followed by a pointer whose width differs by target.
        require(name != 'folding' or i == start - 1, 'trailing folding slot')
        logical, physical, kind = OPTIONS[name]
        count += logical
        for _ in range(physical):
            offset -= 8 if kind == 'D' else 4
            require(count <= 16 and offset >= -256, 'option buffer')
            slots[offset] = kind
    require(2 <= int(meta.get('version', 0)) <= 9, 'version')
    require(de in (-1, 0, 4) and de == int(meta.get('deoption', 0)), 'DE')
    return slots, bytes.fromhex(''.join(code))


def disassemble(code):
    proc = subprocess.run(['ndisasm', '-b', '32', '-'], input=code,
                          capture_output=True, check=True, timeout=4)
    ops, pos = [], 0
    for line in proc.stdout.decode('ascii').splitlines():
        parts = line.split(None, 3)
        require(len(parts) >= 3 and parts[0] == f'{pos:08X}', 'disassembly gap or wrap')
        raw = parts[1]
        require(raw and len(raw) % 2 == 0 and
                code[pos:pos + len(raw) // 2].hex().upper() == raw, 'disassembly bytes')
        ops.append((parts[2], parts[3] if len(parts) == 4 else ''))
        pos += len(raw) // 2
    require(pos == len(code), 'incomplete disassembly')
    return ops


def frame(ops):
    """Strip only the standard Delphi frame, with matched register saves."""
    require(ops[:2] == [('push', 'ebp'), ('mov', 'ebp,esp')] and
            ops[-2:] == [('pop', 'ebp'), ('ret', '0x8')], 'callback frame')
    body = ops[2:-2]
    size = 0
    if body and body[0][0] == 'sub':
        match = re.fullmatch(r'esp,(0x[0-9a-f]+)', body.pop(0)[1])
        require(match, 'unknown local allocation')
        size = int(match[1], 16)
        require(0 < size <= 256 and size % 8 == 0, 'local size')
    if body and body[-1] == ('mov', 'esp,ebp'):
        body.pop()
    else:
        require(size == 0, 'frame not restored')
    saved = set()
    while body and body[0][0] == 'push':
        reg = body.pop(0)[1]
        require(reg in ('eax', 'ebx', 'esi', 'edi') and reg not in saved and
                body and body.pop() == ('pop', reg), 'register saves')
        saved.add(reg)
    return size, saved, body


# None of the Win32 register assignments, frame offsets or pointers are
# usable on Win64. Resolve the access to a named field or local first.
JULIA = {24: 'J1', 32: 'J2', 40: 'J3', -56: 'J4'}
READ_ONLY = {0: 'C1', 8: 'C2', 16: 'C3', 56: 'Rout'}
COORD = {('x', 0): 'x', ('y', 0): 'y', ('z', 0): 'z', ('z', 8): 'w'}
REG = {'x': 'rcx', 'y': 'rdx', 'z': 'r8', 'w': 'r9'}
MEMORY = re.compile(r'(qword|dword) \[(e[a-z]{2})([+-]0x[0-9a-f]+)?\]')


class Formula:
    def __init__(self, slots, size, saved):
        self.slots, self.size, self.saved = slots, size, saved
        self.reg = {'eax': 'x', 'edx': 'y', 'ecx': 'z', 'ebp': 'local'}
        self.params, self.iteration, self.written = False, False, False
        self.locals, self.coords = set(), set()
        self.depth, self.lines = 0, []

    def move(self, args):
        dst, _, src = args.partition(',')
        require(dst in ('ebx', 'esi', 'edi', 'eax') and
                (dst in self.saved or dst == 'eax'), 'register destination')
        if src == '[ebp+0x8]':
            self.reg[dst] = 'iteration'
        elif src in self.reg and self.reg[src] != 'local':
            self.reg[dst] = self.reg[src]
        else:
            match = re.fullmatch(r'\[(e[a-z]{2})\+0x30\]', src)
            require(match and self.reg.get(match[1]) == 'iteration', 'pointer source')
            self.reg[dst] = 'params'

    def address(self, args, write=False):
        m = MEMORY.fullmatch(args)
        require(m and m[2] in self.reg, 'address')
        width, base, n = m[1], self.reg[m[2]], int(m[3] or '0', 0)
        if base == 'params':
            kind = self.slots.get(n)
            require(not write and kind == ('D' if width == 'qword' else 'S'), 'parameter slot')
            self.params = True
            return f'{width} ptr [r10{n:+d}]'
        require(width == 'qword', 'expected Double')
        if base == 'local':
            require(-self.size <= n < 0 and n % 8 == 0, 'local slot')
            require(write or n in self.locals, 'uninitialized local')
            self.locals.add(n)
            return f'D{-n // 8}'
        self.written |= write
        if base == 'iteration':
            require(n in JULIA or (not write and n in READ_ONLY), 'iteration field')
            self.iteration = True
            if n == -56:
                return 'qword ptr [rax+TIteration3Dext.J4-TIteration3Dext.C1]'
            field = JULIA[n] if n in JULIA else READ_ONLY[n]
            return f'qword ptr [rax+TIteration3D.{field}]'
        require((base, n) in COORD, 'coordinate')
        key = COORD[base, n]
        self.coords.add(key)
        return f'qword ptr [{REG[key]}]'

    def emit(self, op, start=False):
        # Group a load with the operations on that value, keeping lines short.
        if start or not self.lines or len(self.lines[-1]) + len(op) > 79:
            self.lines.append('    ' + op)
        else:
            self.lines[-1] += '; ' + op

    def step(self, op, args):
        if op == 'mov':
            self.move(args)
            return
        if op in ('nop', 'fnop') and not args:
            return
        target = re.fullmatch(r'(to )?st([0-7])', args)
        i = int(target[2]) if target else None
        require(i is None or i < self.depth, 'stack read')
        to = bool(target and target[1])
        if op == 'fld' and not to:
            arg = f'st({i})' if target else self.address(args)
            self.emit(f'fld {arg}', start=True)
            self.depth += 1
        elif op in ('fld1', 'fldz', 'fldpi') and not args:
            self.emit(op, start=True)
            self.depth += 1
        else:
            require(self.depth > 0, 'empty stack')
            if op in ('fst', 'fstp') and not to:
                arg = f'st({i})' if target else self.address(args, write=True)
                self.emit(f'{op} {arg}')
                self.depth -= int(op == 'fstp')
            elif op == 'fxch' and target and not to:
                self.emit(f'fxch st({i})', start=True)
            elif op == 'fpatan' and not args:
                require(self.depth > 1, 'arctangent operands')
                self.emit(op)
                self.depth -= 1
            elif op == 'fsincos' and not args:
                # FSINCOS omits its push for out-of-range arguments.
                self.emit('fld st(0); fsin; fxch st(1); fcos', start=True)
                self.depth += 1
            elif op in ('fabs', 'fchs', 'fsqrt', 'fsin', 'fcos') and not args:
                self.emit(op)
            else:
                require(re.fullmatch(r'f(add|mul|subr?|divr?)p?', op), 'instruction')
                pop = op.endswith('p')
                if pop or to:
                    require(target and i > 0 and not (pop and to), 'target')
                    self.emit(f'{op} st({i}),st(0)')
                    self.depth -= int(pop)
                elif target:
                    self.emit(f'{op} st(0),st({i})')
                else:
                    self.emit(f'{op} {self.address(args)}')
        require(self.depth <= 8, 'stack overflow')

    def pascal(self, proc):
        require(self.depth == 0 and self.written, 'unbalanced stack or no output')
        lines = [f'procedure {proc}(var x, y, z, w: Double; It: TPIteration3D);',
                 'var SavedCW, TargetCW: Word;']
        if self.locals:
            names = [f'D{-n // 8}' for n in sorted(self.locals, reverse=True)]
            lines.append('    ' + ', '.join(names) + ': Double;')
        lines.extend(['begin', '  asm', '    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW'])
        regs = []
        if self.iteration or self.params:
            lines.append('    mov rax,It')
            regs.append('rax')
        if self.params:
            lines.append('    mov r10,[rax+TIteration3D.PVar]')
            regs.append('r10')
        coords = [key for key in REG if key in self.coords]
        if coords:
            lines.append('    ' + '; '.join(f'mov {REG[k]},{k}' for k in coords))
            regs.extend(REG[k] for k in coords)
        lines.extend(self.lines)
        lines.append('    fnclex; fldcw SavedCW')
        lines.append('  end [' + ','.join(repr(r) for r in regs) + '];')
        return '\n'.join(lines + ['end;', ''])


def translate(folder, filename, digest, de):
    stem = filename[:-4]
    require(re.fullmatch(r'[A-Za-z0-9_ .-]{1,31}\.m3f', filename), 'stock filename')
    require(re.fullmatch(r'[0-9A-F]{64}', digest), 'digest format')
    with (folder / filename).open('rb') as f:
        raw = f.read(8193)
    require(0 < len(raw) <= 8192, 'file size')
    data = raw.replace(b'\r\n', b'\n')
    require(hashlib.sha256(data).hexdigest().upper() == digest, 'digest mismatch')
    slots, code = parse(data, de)
    size, saved, body = frame(disassemble(code))
    formula = Formula(slots, size, saved)
    for op, args in body:
        try:
            formula.step(op, args)
        except Reject as e:
            raise Reject(f'{e} at {op} {args}'.rstrip()) from e
    proc = 'NativeExpr_' + re.sub('[^A-Za-z0-9_]', '_', stem)
    pascal = formula.pascal(proc)
    entry = (f"    (Name: '{stem}'; DE: {de}; Apply: {proc};\n"
             f"     Digest: '{digest}')")
    return proc, pascal, entry


def generate():
    procedures, entries, symbols = [], [], set()
    for line in MANIFEST.read_text('ascii').splitlines():
        if not line.strip() or line.startswith('#'):
            continue
        filename, digest, de = line.split('\t')
        try:
            proc, source, entry = translate(ROOT / 'M3Formulas', filename, digest, int(de))
            require(proc.lower() not in symbols, 'duplicate Pascal identifier')
        except Reject as e:
            raise Reject(f'{filename}: {e}') from e
        symbols.add(proc.lower())
        procedures.append(source)
        entries.append(entry)
    require(entries, 'empty selection')
    return '\n'.join([
        '// Generated by tools/prepare_stock_expressions.py. See the M3Formulas files',
        '// for each original formula, its parameters and author credits.',
        '// Keep the Win32 worker precision and extended exponent range until',
        '// an explicit store. D variables are the original Double spills.',
        '// RCX/RDX/R8/R9 address x/y/z/w. RAX points to It, R10 to its PVar.',
        '{$push}',
        '{$asmmode intel}',
        '',
        *procedures,
        '{$pop}',
        'const',
        f'  StockExpressions: array[0..{len(entries)-1}] of TNativeFormula = (',
        ',\n'.join(entries),
        '  );',
        '',
    ]).encode('ascii')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--write', action='store_true', help='replace NativeExpressions.inc')
    args = parser.parse_args()
    result = generate()
    if args.write:
        OUTPUT.write_bytes(result)
    elif OUTPUT.read_bytes().replace(b'\r\n', b'\n') != result:
        raise SystemExit('NativeExpressions.inc differs from the verified expressions')
    print('Verified', OUTPUT.name)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
        sys.exit(f'{Path(__file__).name}: {error}')
