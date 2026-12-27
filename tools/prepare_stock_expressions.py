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


class Value:
    """Immutable expression dependencies. Formatting happens in creation order."""

    def __init__(self, pattern, inputs, store):
        self.pattern, self.inputs, self.store = pattern, inputs, store
        self.uses = 0
        for x in inputs:
            x.uses += 1


# Win32 offsets are mapped to Pascal fields, never reused as native offsets.
JULIA = {24: 'It^.J1', 32: 'It^.J2', 40: 'It^.J3', -56: 'ExtIteration(It)^.J4'}
READ_ONLY = {0: 'It^.C1', 8: 'It^.C2', 16: 'It^.C3', 56: 'It^.Rout'}
COORD = {('x', 0): 'x', ('y', 0): 'y', ('z', 0): 'z', ('z', 8): 'w'}
MEMORY = re.compile(r'(qword|dword) \[(e[a-z]{2})([+-]0x[0-9a-f]+)?\]')
UNARY = {'fabs': 'Abs({})', 'fchs': '(-{})', 'fsqrt': 'Sqrt({})',
         'fsin': 'Sin({})', 'fcos': 'Cos({})'}
SYMBOL = {'add': '+', 'sub': '-', 'mul': '*', 'div': '/'}


class Formula:
    def __init__(self, slots, size, saved):
        self.slots, self.size, self.saved = slots, size, saved
        self.reg = {'eax': 'x', 'edx': 'y', 'ecx': 'z', 'ebp': 'local'}
        self.memory, self.outputs = {}, {}
        self.stack, self.values = [], []

    def expr(self, pattern, *inputs, store=False):
        value = Value(pattern, inputs, store)
        self.values.append(value)
        return value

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
            if n < 0:
                return f'Option{kind}(It^.PVar, {-n})'
            return f'PDouble(It^.PVar)[{n // 8}]'
        require(width == 'qword', 'expected Double')
        if base == 'local':
            require(-self.size <= n < 0 and n % 8 == 0, 'local slot')
            return n
        if base == 'iteration':
            if not write and n in READ_ONLY:
                return READ_ONLY[n]
            require(n in JULIA, 'iteration field')
            return JULIA[n]
        require((base, n) in COORD, 'coordinate')
        return COORD[base, n]

    def read(self, args):
        key = self.address(args)
        if key in self.memory:
            return self.memory[key]
        require(isinstance(key, str), 'uninitialized local')
        return self.expr(key.replace('OptionS(', 'ExpressionSingle('))

    def store(self, args):
        key = self.address(args, write=True)
        # FST rounds just the memory copy. The stack still holds the old value.
        value = self.expr('{}', self.stack[0], store=True)
        self.memory[key] = value
        if isinstance(key, str):
            self.outputs[key] = value

    def binary(self, op, args, index):
        m = re.fullmatch(r'f(add|sub|mul|div)(r?)(p?)', op)
        require(m and (not m[2] or m[1] in ('sub', 'div')), 'instruction')
        pop, to = bool(m[3]), args.startswith('to ')
        if pop or to:
            require(index is not None and index > 0 and not (pop and to), 'target')
            dst, other = index, self.stack[0]
        else:
            dst = 0
            other = self.read(args) if index is None else self.stack[index]
        a, b = self.stack[dst], other
        if m[2]:
            a, b = b, a
        if m[1] == 'mul' and a is b:
            result = self.expr('Sqr({})', a)
        else:
            result = self.expr('({} ' + SYMBOL[m[1]] + ' {})', a, b)
        self.stack[dst] = result
        if pop:
            self.stack.pop(0)

    def step(self, op, args):
        st = self.stack
        if op == 'mov':
            self.move(args)
            return
        if op in ('nop', 'fnop') and not args:
            return
        target = re.fullmatch(r'(to )?st([0-7])', args)
        i = int(target[2]) if target else None
        require(i is None or i < len(st), 'stack read')
        if op == 'fld' and not args.startswith('to '):
            st.insert(0, self.read(args) if i is None else st[i])
        elif op in ('fld1', 'fldz', 'fldpi') and not args:
            st.insert(0, self.expr({'fld1': '1.0', 'fldz': '0.0', 'fldpi': 'Pi'}[op]))
        else:
            require(st, 'empty stack')
            if op in ('fst', 'fstp') and not args.startswith('to '):
                if i is None:
                    self.store(args)
                else:
                    st[i] = st[0]
                if op == 'fstp':
                    st.pop(0)
            elif op == 'fxch' and i is not None and not target[1]:
                st[0], st[i] = st[i], st[0]
            elif op == 'fpatan' and not args:
                require(len(st) > 1, 'arctangent operands')
                st[:2] = [self.expr('StockAngle({}, {})', st[1], st[0])]
            elif op == 'fsincos' and not args:
                st[:1] = [self.expr('Cos({})', st[0]), self.expr('Sin({})', st[0])]
            elif op in UNARY and not args:
                st[0] = self.expr(UNARY[op], st[0])
            else:
                self.binary(op, args, i)
        require(len(st) <= 8, 'stack overflow')

    def pascal(self, proc):
        require(not self.stack and self.outputs, 'unbalanced stack or no output')
        lines, decl = [], {'D': [], 'T': []}
        for value in self.values:
            text = value.pattern.format(*(arg.text for arg in value.inputs))
            if value.store or (value.inputs and (value.uses > 1 or len(text) > 64)):
                prefix = 'D' if value.store else 'T'
                name = prefix + str(len(decl[prefix]) + 1)
                decl[prefix].append(name)
                lines.append(f'  {name} := {text};')
                text = name
                value.local = name
            value.text = text
        # Commit final versions together so an old input can never alias a new one.
        for key, value in self.outputs.items():
            lines.append(f'  {key} := {value.local};')
        header = [f'procedure {proc}(var x, y, z, w: Double; It: TPIteration3D);', 'var']
        for names in decl.values():
            for start in range(0, len(names), 12):
                header.append('  ' + ', '.join(names[start:start + 12]) + ': Double;')
        return '\n'.join(header + ['begin'] + lines + ['end;', ''])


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
        '// D variables are stores, T variables hold reused or long expressions.',
        '// Win64 uses Double for both. Assign the final outputs together.',
        '',
        'function ExpressionSingle(P: Pointer; Distance: PtrUInt): Double; inline;',
        'begin',
        '  Result := OptionS(P, Distance);',
        'end;',
        '',
        *procedures,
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
