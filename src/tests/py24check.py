"""Checks that script sources run on the game's Python 2.4.1 (static: syntax, builtins, methods, modules, our own rules).

  python tests/py24check.py file.py [...]        checks files with Python source (Python inside C strings is not looked at:
                                                 write it to a file first, as "pytest.exe dump" does for pyrun.c)
  python tests/py24check.py --selftest           tests/py24samples.py
Exit code 0 = clean. The real compiler is the stricter judge of syntax: pytest.exe script <wic.exe> <pyoDir> ... compiles
with the interpreter of the game. This check also finds what compiles there but fails at run time.
The source is first turned from Python 2 into Python 3 syntax token by token (line numbers stay), then the ast is searched."""
import ast
import builtins
import io
import os
import re
import sys
import tokenize

PY2_ONLY = set('apply basestring buffer cmp coerce execfile file intern long raw_input reduce reload unichr unicode xrange '
               'StandardError'.split())
NOT_IN_24 = set(n for n in dir(builtins) if not n.startswith('_')) - set(
    'abs bool callable chr classmethod compile complex copyright credits delattr dict dir divmod enumerate eval exit filter float '
    'frozenset getattr globals hasattr hash help hex id input int isinstance issubclass iter len license list locals map max min '
    'object oct open ord pow property quit range repr reversed round set setattr slice sorted staticmethod str sum super tuple type '
    'vars zip True False None Ellipsis NotImplemented ArithmeticError AssertionError AttributeError DeprecationWarning EOFError '
    'EnvironmentError Exception FloatingPointError FutureWarning IOError ImportError IndentationError IndexError KeyError '
    'KeyboardInterrupt LookupError MemoryError NameError NotImplementedError OSError OverflowError PendingDeprecationWarning '
    'ReferenceError RuntimeError RuntimeWarning StopIteration SyntaxError SyntaxWarning SystemError SystemExit TabError TypeError '
    'UnboundLocalError UnicodeDecodeError UnicodeEncodeError UnicodeError UnicodeTranslateError UserWarning ValueError Warning '
    'WindowsError ZeroDivisionError'.split())
MODULES = set('''_bisect _codecs _heapq _random _sre _weakref __main__ array binascii cPickle cStringIO cmath collections datetime errno
    gc imp itertools marshal math md5 nt operator parser regex sha signal strop struct sys thread time zipimport exceptions
    copy_reg linecache ntpath os random types userdict warnings stat
    base wicg wicp wic ccamera cmovieplayer csound serverimports clientimports server client server_autogen serverplay clientplay mapvars
    area building common debug game gameobject gamesettings globals instance persistence player position profiler team trigger unit
    unittypes wicg_common wico_common wicp_common gui_widget_names group reaction wicgame wicmath camera'''.split())
BAD_NAMES_FROM = {'collections': 'defaultdict namedtuple Counter OrderedDict'.split(), 'itertools': 'product permutations '
                  'combinations chain_from_iterable'.split(), 'math': 'isnan isinf trunc copysign fsum'.split()}
BAD_METHODS = {'format': 'str.format is 2.6', 'partition': '2.5', 'rpartition': '2.5', 'bit_length': '2.7', 'isdisjoint': '2.6',
               'total_seconds': '2.7'}


class Problem(Exception):
    pass


def tokens(src):
    """tokenize that survives Python 2 tokens; returns a list of [type, string, (row, col), (row, col)]"""
    out = []
    g = tokenize.generate_tokens(io.StringIO(src).readline)
    for t in g:
        out.append([t.type, t.string, t.start, t.end])
    return out


def convert(src, report, rules=True):
    """Python 2 -> 3 for the few statements that 3 cannot parse. One edit list per line; positions from the tokenizer."""
    pat = re.compile(r'''(?P<s>[rRuU]{0,2}(?:\'\'\'(?:\\.|[^\\])*?\'\'\'|"""(?:\\.|[^\\])*?"""|'(?:\\.|[^\\'\n])*'|"(?:\\.|[^\\"\n])*"))'''
                     r'''|(?P<c>\#[^\n]*)|(?P<b>`)|(?P<ne><>)|(?P<n>(?<![\w.])(?:0[xX][0-9a-fA-F]+|\d+)[lL]\b)|(?P<o>(?<![\w.])0\d+(?![\w.]))'''
                     r'''|(?P<new>(?<![\w.])0[bBoO]\d+|(?<![\w.])\d+(?:_\d+)+|(?<![\w])(?:[bB][rR]?|[rR][bB]|[fF][rR]?|[rR][fF])(?=['"]))''', re.S)
    line = lambda p: src.count('\n', 0, p) + 1

    def rep(m):
        k = m.lastgroup
        if k == 'b':
            if rules:
                report(line(m.start()), 'backticks: use repr()')
            return ' '
        if k == 'ne':
            return '!='
        if k == 'n':
            return m.group()[:-1] + ' '
        if k == 'o':
            return '0o' + m.group()[1:] if set(m.group()[1:]) <= set('01234567') else m.group()
        if k == 'new':
            report(line(m.start()), 'literal %r is newer than Python 2.4' % m.group())
            return '0' if m.group()[0].isdigit() else ''
        if k == 's' and m.group()[:2].lower() in ('ur',):
            return m.group()[2:]
        return m.group()
    src = pat.sub(rep, src)
    toks = tokens(src)
    lines = src.split('\n')
    edits = []
    NL = (tokenize.NEWLINE, tokenize.ENDMARKER)
    i = 0
    start = True
    while i < len(toks):
        typ, s, a, b = toks[i]
        if typ in (tokenize.INDENT, tokenize.DEDENT, tokenize.NL, tokenize.COMMENT):
            i += 1
            continue
        if start and s in ('print', 'exec', 'raise', 'except') and typ == tokenize.NAME:
            j = i + 1
            depth = 0
            commas = []
            inat = None
            while toks[j][0] not in NL and not (depth == 0 and toks[j][1] in (';',) or depth == 0 and toks[j][1] == ':' and s == 'except'):
                t = toks[j]
                if t[0] == tokenize.OP and t[1] in '([{':
                    depth += 1
                elif t[0] == tokenize.OP and t[1] in ')]}':
                    depth -= 1
                elif depth == 0 and t[1] == ',':
                    commas.append(t)
                elif depth == 0 and t[1] == 'in' and inat is None:
                    inat = t
                elif depth == 0 and s == 'except' and t[1] == 'as':
                    report(t[2][0], '"except X as e" is 2.6: write "except X, e"')
                j += 1
            end = toks[j - 1][3]
            for k in range(j - 1, i, -1):
                if toks[k][0] not in (tokenize.COMMENT, tokenize.NL):
                    end = toks[k][3]
                    break
            if s == 'print':
                first = toks[i + 1]
                if first[0] in NL or first[1] == ';' or first[0] == tokenize.COMMENT:
                    edits.append((b[0], b[1], b[1], '()'))
                elif first[1] == '>>':
                    edits.append((b[0], b[1], first[3][1], '('))
                    edits.append((end[0], end[1], end[1], ')'))
                else:
                    edits.append((b[0], b[1], b[1], '(('))
                    edits.append((end[0], end[1], end[1], '))'))
            elif s == 'exec':
                edits.append((b[0], b[1], b[1], '('))
                if inat:
                    edits.append((inat[2][0], inat[2][1], inat[3][1], ', '))
                edits.append((end[0], end[1], end[1], ')'))
            elif s == 'raise' and commas:
                c = commas[0]
                edits.append((c[2][0], c[2][1], c[3][1], '('))
                edits.append((end[0], end[1], end[1], ')'))
            elif s == 'except' and commas:
                c = commas[-1]
                edits.append((c[2][0], c[2][1], c[3][1], ' as '))
            i = j
            start = False
            continue
        if start and s == 'class' and toks[i + 2][1] == '(' and toks[i + 3][1] == ')':
            report(a[0], '"class X():" is a syntax error in 2.4: write "class X:" or "class X(object):"')
        start = typ in NL or s == ';' or (s == ':' and typ == tokenize.OP)
        i += 1
    for row, c0, c1, text in sorted(edits, reverse=True):
        l = lines[row - 1]
        lines[row - 1] = l[:c0] + text + l[c1:]
    return '\n'.join(lines)


def check(src, name='<source>', rules=True):
    """list of (line, text)"""
    out = []

    def report(line, text):
        if (line, text) not in out:
            out.append((line, text))
    for n, l in enumerate(src.split('\n'), 1):
        if any(ord(c) > 126 or (ord(c) < 32 and c not in '\t\r') for c in l):
            report(n, 'not plain ASCII (the source reaches the interpreter as bytes without a coding line)')
    src = src.replace('\r\n', '\n')
    try:
        tree = ast.parse(convert(src, report, rules), name)
    except (SyntaxError, tokenize.TokenError) as e:
        report(getattr(e, 'lineno', None) or 0, 'syntax: %s' % (getattr(e, 'msg', None) or e))
        return sorted(out)
    defined = set()
    for n in ast.walk(tree):
        if isinstance(n, (ast.FunctionDef, ast.ClassDef)):
            defined.add(n.name)
        elif isinstance(n, ast.Name) and isinstance(n.ctx, ast.Store):
            defined.add(n.id)
        elif isinstance(n, ast.arg):
            defined.add(n.arg)
        elif isinstance(n, ast.alias):
            defined.add((n.asname or n.name).split('.')[0])
    new = {ast.IfExp: 'conditional expression (2.5): use if/else', ast.With: '"with" (2.5)', ast.JoinedStr: 'f-string', ast.Set: 'set literal: set([...])',
           ast.SetComp: 'set comprehension', ast.DictComp: 'dict comprehension: dict([...])', ast.NamedExpr: '":="', ast.Nonlocal: 'nonlocal',
           ast.YieldFrom: 'yield from', ast.AsyncFunctionDef: 'async', ast.Await: 'await', ast.AnnAssign: 'annotation', ast.MatMult: '@ operator',
           ast.Match: 'match', ast.TryStar: 'except*'}
    if hasattr(ast, 'TypeAlias'):
        new[ast.TypeAlias] = 'type alias'

    def yields(body):
        for s in body:
            for n in ast.walk(s):
                if isinstance(n, (ast.Yield, ast.YieldFrom)):
                    return True
        return False
    stmt_yields = set(id(n.value) for n in ast.walk(tree) if isinstance(n, ast.Expr) and isinstance(n.value, ast.Yield))
    in_func = set()
    for f in ast.walk(tree):
        if isinstance(f, (ast.FunctionDef, ast.Lambda)):
            for n in ast.walk(f):
                in_func.add(id(n))
    for n in ast.walk(tree):
        line = getattr(n, 'lineno', 0)
        for k in new:
            if isinstance(n, k):
                report(line, new[k] + ' does not exist in Python 2.4')
        if isinstance(n, ast.Try):
            if n.finalbody and n.handlers:
                report(line, 'try/except/finally in one statement (2.5): nest two try statements')
            if n.finalbody and yields(n.body):
                report(line, 'yield inside try/finally (2.5)')
        elif isinstance(n, ast.Yield):
            if id(n) not in stmt_yields or n.value is None:
                report(line, 'yield as an expression (2.5)')
            elif id(n) not in in_func:
                report(line, 'yield outside a function')
        elif isinstance(n, ast.ClassDef) and (n.decorator_list or n.keywords):
            report(line, 'class decorator / keyword (2.6)')
        elif isinstance(n, (ast.FunctionDef, ast.Lambda)):
            a = n.args
            if a.kwonlyargs or a.posonlyargs:
                report(line, 'keyword-only / positional-only arguments')
            if getattr(n, 'returns', None) or any(x.annotation for x in a.args + [y for y in (a.vararg, a.kwarg) if y]):
                report(line, 'annotation')
        elif isinstance(n, ast.Call):
            star = False
            for x in n.args:
                if isinstance(x, ast.Starred):
                    if star:
                        report(line, 'two * arguments')
                    star = True
                elif star:
                    report(line, 'positional argument after *args (2.6+)')
            name_ = n.func.id if isinstance(n.func, ast.Name) else None
            keys = [k.arg for k in n.keywords]
            if rules and name_ in ('min', 'max') and keys and name_ not in defined:
                report(line, '%s(key=...) is 2.5' % name_)
            if rules and name_ == 'enumerate' and len(n.args) + len(keys) > 1:
                report(line, 'enumerate(x, start) is 2.6')
            if name_ == 'print' and keys:
                report(line, 'print() as a function')
            if rules and isinstance(n.func, ast.Attribute):
                at = n.func.attr
                if at in ('startswith', 'endswith') and n.args and isinstance(n.args[0], ast.Tuple):
                    report(line, '%s(tuple) is 2.5' % at)
                if at in ('encode', 'decode'):
                    report(line, '.%s(): the game ships no "encodings": _codecs.utf_8_encode(u)[0] / utf_8_decode(s)[0]' % at)
                if at in ('exit', '_exit') and isinstance(n.func.value, ast.Name) and n.func.value.id in ('sys', 'os', 'nt'):
                    report(line, 'ends the process of the game')
        elif isinstance(n, ast.ImportFrom) and n.level:
            report(line, 'relative import (2.5)')
        if isinstance(n, ast.Starred) and isinstance(n.ctx, ast.Store):
            report(line, 'starred assignment')
        if not rules:
            continue
        if isinstance(n, ast.Name) and isinstance(n.ctx, ast.Load) and n.id not in defined:
            if n.id in NOT_IN_24 and n.id not in PY2_ONLY and n.id not in ('print', 'exec'):
                report(line, 'builtin %s() does not exist in Python 2.4' % n.id)
            if n.id in ('SystemExit', 'exit', 'quit', 'input', 'raw_input'):
                report(line, '%s ends or blocks the process of the game' % n.id)
        if isinstance(n, ast.Attribute) and n.attr in BAD_METHODS:
            report(line, '.%s: %s' % (n.attr, BAD_METHODS[n.attr]))
        names = []
        if isinstance(n, ast.Import):
            names = [(x.name, None) for x in n.names]
        elif isinstance(n, ast.ImportFrom) and n.module:
            names = [(n.module, x.name) for x in n.names]
        for m, what in names:
            top = m.split('.')[0]
            if top not in MODULES and not top.startswith(('wf_', '_wf')) and top != 'wicsim':
                report(line, 'module %s is not part of the game' % m)
            if what in BAD_NAMES_FROM.get(m, ()):
                report(line, '%s.%s is newer than 2.4' % (m, what))
    return sorted(out)


def selftest():
    ns = {}
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'py24samples.py')
    tree = ast.parse(open(path, encoding='ascii').read())
    samples = ast.literal_eval(next(n.value for n in tree.body if isinstance(n, ast.Assign) and n.targets[0].id == 'SAMPLES'))
    bad = 0
    for i, (src, compiles, allowed) in enumerate(samples):
        hard = check(src, rules=False)
        full = check(src)
        if bool(compiles) != (not hard) or bool(allowed) != (not full):
            bad += 1
            print('FAIL sample %d %r\n     syntax only: %s\n     all rules: %s' % (i, src, hard, full))
    print('%d samples, %d wrong' % (len(samples), bad))
    return bad


def main(args):
    if args == ['--selftest']:
        return 1 if selftest() else 0
    if not args:
        print(__doc__)
        return 2
    n = 0
    for f in args:
        raw = open(f, 'rb').read()
        if raw[:3] == b'\xef\xbb\xbf':
            print('%s:1: UTF-8 BOM (Python 2.4 reports a syntax error)' % f)
            n += 1
            raw = raw[3:]
        for line, text in check(raw.decode('latin-1'), f):
            print('%s:%d: %s' % (f, line, text))
            n += 1
    print('%d file(s), %d problem(s)' % (len(args), n))
    return 1 if n else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
