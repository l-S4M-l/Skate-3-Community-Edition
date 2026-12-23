#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Folds the translator's fetch-constant cases out of one translated program (HOST; research/SHADER_LEAN.md).

The translated programs read the console's texture fetch constants (`fetch`) and sign words (`signs`) for every texture
fetch: sign mode per channel, exponent bias, LOD bias. The port fills only each texture's size; every other word is zero.
glslc -O (spirv-opt) keeps all of it: it does not fold bitfieldExtract of a constant, nor a `precise` operation on
constants. fold() names the size words, writes the zero words as literals and evaluates the declarations that are then
constant, so the dead sign / bias cases compile out. The values a pixel computes are unchanged: only expressions whose
operands are all constants are replaced, by their exact value.

  python -B tools/shader_fold.py     the self-check
"""
import collections
import math
import os
import re
import struct

_INIT = re.compile(r'uvec4 fetch\[48\];\s*uvec4 signs\[2\];\s*for\(int i=0;i<48;\+\+i\)fetch\[i\]=uvec4\(0\);\s*signs\[0\]=signs\[1\]=uvec4\(0\);')
_DECL = re.compile(r'^(\s*)(?:precise )?(float|int|uint|bool) (_\d+) = (.+);$')
_NAMES = {'float': float, 'int': int, 'uint': lambda v: int(v) & 0xffffffff, 'exp2': lambda v: 2.0 ** v, 'ldexp': math.ldexp,
          'true': True, 'false': False}


def _extract(value, offset, bits):
    if value != 0:
        raise ValueError('only the zero words are folded')
    return 0


def _constant(kind, expr):
    """The GLSL literal of a constant expression, or None."""
    py = re.sub(r'\b(\d+)u\b', r'\1', expr).replace('&&', ' and ').replace('||', ' or ')
    py = re.sub(r'!(?!=)', ' not ', py)
    if set(re.findall(r'[A-Za-z_]\w*', re.sub(r'\b\d+\.?\d*(e[-+]?\d+)?\b', '', py))) - set(_NAMES) - {'bitfieldExtract', 'and', 'or', 'not'}:
        return None
    try:
        value = eval(py.replace('true', 'True').replace('false', 'False'), {'__builtins__': {}}, {**_NAMES, 'bitfieldExtract': _extract})
    except (ValueError, ArithmeticError, TypeError, SyntaxError):
        return None
    if kind == 'bool':
        return 'true' if value else 'false'
    if kind == 'float':
        value = float(value)
        if not math.isfinite(value) or struct.unpack('f', struct.pack('f', value))[0] != value:
            return None  # not exact in a float: left for the GPU's own arithmetic
        return repr(value)
    return f'{int(value)}u' if kind == 'uint' else str(int(value))


def fold(code, switches=os.environ):
    """One program function's text (its setup and translated body) with the constant fetch words folded."""
    if switches.get('SKATE3_SHADER_FOLD') == '0':  # the translator's text as it was (A/B, picture checks)
        return code
    sizes = sorted(set(re.findall(r'fetch\[(\d+)\]\[(\d)\]=', code)), key=lambda s: (int(s[0]), int(s[1])))
    code, found = _INIT.subn(''.join(f'uint s3_fetch_{i}_{c};' for i, c in sizes), code)
    if found != 1:
        raise ValueError('fetch constant setup not recognised')
    code = re.sub(r'fetch\[(\d+)\]\[(\d)\]=', r's3_fetch_\1_\2=', code)
    code = re.sub(r'fetch\[(\d+)\]\.([xyzw])',
                  lambda m: f's3_fetch_{m[1]}_{"xyzw".index(m[2])}' if (m[1], str('xyzw'.index(m[2]))) in sizes else '0u', code)
    code = re.sub(r'signs\[[01]\]\.[xyzw]', '0u', code)
    if re.search(r'\b(fetch|signs)\b', code):
        raise ValueError('a fetch constant read this pass does not know')
    assigned = collections.Counter(re.findall(r'\b(_\d+)\s*[-+*/]?=(?!=)', code))
    known, out = {}, []
    for line in code.split('\n'):
        if known:
            line = re.sub(r'\b_\d+\b', lambda m: known.get(m[0], m[0]), line)
            line = re.sub(r' \* 1\.0(?=[;)])', '', line)  # x * 1.0 is x for every x
        m = _DECL.match(line)
        # an SSA temporary only: a variable assigned again later (a loop's) keeps its declaration
        if m and assigned[m[3]] == 1:
            literal = _constant(m[2], m[4])
            if literal is not None:
                known[m[3]] = literal
                continue
        out.append(line)
    code = '\n'.join(out)
    if switches.get('SKATE3_SHADER_LOOSE') == '1':  # EXPERIMENT (not exact): no `precise`, plain min / clamp
        code = re.sub(r'\bprecise ', '', code).replace('spvNMin(', 'min(').replace('spvNClamp(', 'clamp(').replace('spvNMax(', 'max(')
    return code


# ==== squeeze ==== (research/PERFORMANCE.md section 24) the translator's console rules, by name. The Xenos multiplies 0 by anything
# to 0, adds a rounding offset to every texture coordinate, orders its arithmetic exactly (`precise`) and answers a minimum with a
# compare and a select; every one of them costs the GPU instructions on every operation of every pixel, and none shows on a finite
# value. name_idioms() writes them as macros (renderer/shaders/native_math.glsl), so the same text compiles as the console computes
# (as before) or as a PC GPU does. A fetch whose gradients are its own coordinate's (dFdxCoarse / dFdyCoarse of the same point:
# nearly all) becomes s3_<...>_tex for s3_<...>_grad: the sampler takes those gradients by itself, for less.
_ZERO = re.compile(r'(?<!\w)\((spvNMin\(abs\()')
_ZERO_VECTOR = re.compile(r'mix\((_\d+), vec([234])\(0\.0\), equal\((spvNMin\(abs\()')
_TEXEL = re.compile(r'0\.00146484375 / float\(bitfieldExtract\(s3_fetch_\d+_\d, int\(\d+u\), int\(\d+u\)\) \+ 1u\)')
_GRAD = re.compile(r'\b(s3_\w+)_grad\((sampler\w+\([^;\n]*?\)), (_\d+), (_\d+), (_\d+)\)')
_SCALAR_SELECT = re.compile(r'\(([\w.\[\]]+) (>=|<) ([\w.\[\]]+)\) \? ([\w.\[\]]+) : ([\w.\[\]]+)')


def _closing(code, at):
    """The index of the parenthesis that closes the one at `at`."""
    depth = 0
    for i in range(at, len(code)):
        depth += (code[i] == '(') - (code[i] == ')')
        if depth == 0:
            return i
    raise ValueError('unbalanced expression')


def _arguments(text):
    """The top-level arguments of an argument list's text."""
    out, depth, start = [], 0, 0
    for i, ch in enumerate(text):
        depth += (ch in '([') - (ch in ')]')
        if ch == ',' and depth == 0:
            out.append(text[start:i].strip())
            start = i + 1
    return out + [text[start:].strip()]


def name_idioms(code):
    """One folded program with the console rules above written as macros. A shape this pass does not know stops the build."""
    out, at = [], 0
    while m := _ZERO_VECTOR.search(code, at):  # mix(x, vecN(0.0), equal(spvNMin(abs(a), abs(b)), vecN(0.0)))
        end = _closing(code, code.index('(', m.start(3)))
        tail = f', vec{m[2]}(0.0)))'
        if not code.startswith(tail, end + 1):
            raise ValueError('a zero rule this pass does not know: ' + code[m.start():end + 40])
        out += [code[at:m.start()], f's3_z{m[2]}({code[m.start(3):end + 1]}, {m[1]})']
        at = end + 1 + len(tail)
    code, out, at = ''.join(out) + code[at:], [], 0
    while m := _ZERO.search(code, at):  # (spvNMin(abs(a), abs(b)) == 0.0) ? 0.0 : x
        end = _closing(code, m.start())
        rest = re.compile(r' \? 0\.0 : (_\d+)').match(code, end + 1)
        if not code[m.start() + 1:end].endswith(' == 0.0') or not rest:
            raise ValueError('a zero rule this pass does not know: ' + code[m.start():end + 40])
        out += [code[at:m.start()], f's3_z1({code[m.start() + 1:end - 7]}, {rest[1]})']
        at = rest.end()
    code, out, at = ''.join(out) + code[at:], [], 0
    while (m := re.compile(r'\bmix\(').search(code, at)):  # mix(b, a, greaterThanEqual(a, b)) is max(a, b), with lessThan min(a, b)
        end = _closing(code, m.end() - 1)
        a = _arguments(code[m.end():end])
        test = re.fullmatch(r'(greaterThanEqual|lessThan)\((.*)\)', a[2]) if len(a) == 3 else None
        if test and _arguments(test[2]) == [a[1], a[0]]:
            out += [code[at:m.start()], f's3_v{"max" if test[1][0] == "g" else "min"}({a[1]}, {a[0]})']
            at = end + 1
        else:
            out.append(code[at:m.end()])
            at = m.end()
    code = ''.join(out) + code[at:]
    code = _SCALAR_SELECT.sub(lambda m: f's3_s{"max" if m[2] == ">=" else "min"}({m[1]}, {m[3]})' if (m[1], m[3]) == (m[4], m[5]) else m[0], code)
    point = dict(re.findall(r'\bvec[23] (_\d+) = ([^;\n]+);', code))

    def own_gradients(m):
        d = [re.fullmatch(r'dFd%sCoarse\((_\d+)\)' % axis, point.get(m[k], '')) for axis, k in (('x', 4), ('y', 5))]
        at = point.get(d[0][1], '') if all(d) and d[0][1] == d[1][1] else ''
        plain = at and point.get(m[3]) in (at, re.sub(r'^vec2\((.*)\)$', r'vec3(\1, 0.0)', at))
        return f'{m[1]}_tex({m[2]}, {m[3]}, {m[4]}, {m[5]})' if plain else m[0]
    code = _GRAD.sub(own_gradients, code)
    code = _TEXEL.sub(lambda m: f's3_texel_offset({m[0]})', code)
    code = re.sub(r'\binversesqrt\(', 's3_rsq(', code)
    code = re.sub(r'\blog2\(', 's3_lg2(', code)
    code = re.sub(r'= 1\.0 / ([^;\n]+);', r'= s3_rcp(\1);', code)
    code = re.sub(r'\bprecise ', 's3_precise ', code)
    code = re.sub(r'\bgl_SampleMask\[0\] = int\(4294967295u\);', 's3_whole_mask();', code)
    if 'gl_SampleMask' in code or ' 1.0 / ' in code or _ZERO.search(code) or _ZERO_VECTOR.search(code):
        raise ValueError('a console rule this pass does not know')
    return code


def _selfcheck():
    sample = '\n'.join([
        'uvec4 fetch[48];uvec4 signs[2];for(int i=0;i<48;++i)fetch[i]=uvec4(0);signs[0]=signs[1]=uvec4(0);',
        '{ivec2 size=textureSize(t,0);fetch[8][0]=(uint(size.x-1));}',
        '        precise float _185 = 0.00146484375 / float(bitfieldExtract(fetch[8].x, int(0u), int(13u)) + 1u);',
        '        uint _192 = bitfieldExtract(signs[0].y, int(8u), int(2u));',
        '        bool _193 = _192 == 1u;',
        '        int _202 = int(fetch[8].z);',
        '        precise float _207 = float(bitfieldExtract(_202, int(12u), int(10u))) * 0.03125;',
        '        float _208 = exp2(_207);',
        '        precise vec2 _212 = dFdxCoarse(_209) * _208;',
        '        if (!(_193 && _196))',
        '        switch (_192)',
        '        float _293 = ldexp(1.0, bitfieldExtract(_202, int(13u), int(6u)));',
        '        precise float _294 = _265 * _293;',
        '        float _300 = 0.0;',
        '        _300 = _294;',
        '        precise float _301 = _300 * 0.1;',
    ])
    want = '\n'.join([
        'uint s3_fetch_8_0;',
        '{ivec2 size=textureSize(t,0);s3_fetch_8_0=(uint(size.x-1));}',
        '        precise float _185 = 0.00146484375 / float(bitfieldExtract(s3_fetch_8_0, int(0u), int(13u)) + 1u);',
        '        precise vec2 _212 = dFdxCoarse(_209);',
        '        if (!(false && _196))',
        '        switch (0u)',
        '        precise float _294 = _265;',
        '        float _300 = 0.0;',
        '        _300 = _294;',
        '        precise float _301 = _300 * 0.1;',
    ])
    got = fold(sample, {})
    assert got == want, got
    named = name_idioms('\n'.join([
        '        precise float _9 = ((spvNMin(abs(c[0].zxyw.x), abs(_7)) == 0.0) ? 0.0 : _8) + ((spvNMin(abs(-_1), abs(_2)) == 0.0) ? 0.0 : _3);',
        '        precise vec2 _6 = mix(_5, vec2(0.0), equal(spvNMin(abs(r[8].xy), abs(c[1].xy)), vec2(0.0))) + c[1].zw;',
        '        vec2 _4 = mix(_1, _2, greaterThanEqual(_2, _1)) + mix(r[1].xy, _3, lessThan(_3, r[1].xy)) + mix(_1, _2, greaterThan(_2, _1));',
        '        float _3 = (_8.z >= _8.w) ? _8.z : _8.w; float _2 = (_1 < _2) ? _3 : _2; float _1 = inversesqrt(abs(_2));',
        '        precise float _8 = 1.0 / abs(r[0].z);',
        '        precise float _185 = 0.00146484375 / float(bitfieldExtract(s3_fetch_8_0, int(0u), int(13u)) + 1u);',
        '    gl_SampleMask[0] = int(4294967295u);',
        '        vec2 _11 = vec2(_9, _8); precise vec2 _12 = dFdxCoarse(_11); precise vec2 _13 = dFdyCoarse(_11); vec3 _14 = vec3(_9, _8, 0.0);',
        '        _20 = s3_world_grad(sampler2D(a, b[1]), _14, _12, _13); _21 = s3_world_grad(sampler2D(a, b[1]), _15, _12, _13);']))
    assert named == '\n'.join([
        '        s3_precise float _9 = (s3_z1(spvNMin(abs(c[0].zxyw.x), abs(_7)), _8)) + (s3_z1(spvNMin(abs(-_1), abs(_2)), _3));',
        '        s3_precise vec2 _6 = s3_z2(spvNMin(abs(r[8].xy), abs(c[1].xy)), _5) + c[1].zw;',
        '        vec2 _4 = s3_vmax(_2, _1) + s3_vmin(_3, r[1].xy) + mix(_1, _2, greaterThan(_2, _1));',
        '        float _3 = s3_smax(_8.z, _8.w); float _2 = (_1 < _2) ? _3 : _2; float _1 = s3_rsq(abs(_2));',
        '        s3_precise float _8 = s3_rcp(abs(r[0].z));',
        '        s3_precise float _185 = s3_texel_offset(0.00146484375 / float(bitfieldExtract(s3_fetch_8_0, int(0u), int(13u)) + 1u));',
        '    s3_whole_mask();',
        '        vec2 _11 = vec2(_9, _8); s3_precise vec2 _12 = dFdxCoarse(_11); s3_precise vec2 _13 = dFdyCoarse(_11); vec3 _14 = vec3(_9, _8, 0.0);',
        '        _20 = s3_world_tex(sampler2D(a, b[1]), _14, _12, _13); _21 = s3_world_grad(sampler2D(a, b[1]), _15, _12, _13);']), named
    assert _constant('float', '0.1 * 3.0') is None and _constant('uint', 'bitfieldExtract(4u, int(0u), int(2u))') is None
    for bad in ('uvec4 fetch[48];', sample + '\nuint x = fetch[3].w + signs[1].x + fetch[2];'):
        try:
            fold(bad, {})
        except ValueError:
            continue
        raise AssertionError('unknown fetch use accepted')


_selfcheck()
if __name__ == '__main__':
    print('shader_fold self-check ok')
