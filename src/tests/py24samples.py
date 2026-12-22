# Samples for py24check.py --selftest and for the real compiler (pytest.exe script ... tests/py24samples.py).
SAMPLES = [
    ("x = 1\n", 1, 1),
    ("def f(a, b=2, *c, **d):\n    return a + b\n", 1, 1),
    ("try:\n    f()\nexcept ValueError, e:\n    print e\n", 1, 1),
    ("try:\n    f()\nexcept (ValueError, KeyError), e:\n    pass\nelse:\n    g()\n", 1, 1),
    ("try:\n    f()\nexcept:\n    pass\n", 1, 1),
    ("try:\n    try:\n        f()\n    except:\n        pass\nfinally:\n    g()\n", 1, 1),
    ("print 'a', 1\nprint\nprint >>f, 'x'\nprint 'a',\n", 1, 1),
    ("exec 'x = 1' in {}\nexec 'x = 1'\n", 1, 1),
    ("raise ValueError, 'text'\n", 1, 1),
    ("raise ValueError('text')\n", 1, 1),
    ("a = 10L\nb = 0777\nc = 0xFFL\n", 1, 1),
    ("if a <> b: pass\n", 1, 1),
    ("class A:\n    pass\nclass B(object):\n    x = 1\n", 1, 1),
    ("l = [x for x in y if x]\ng = sum(x for x in y)\n", 1, 1),
    ("@staticmethod\ndef f(): pass\n", 1, 1),
    ("from math import (sin, cos)\nimport wicgame.ai as d\n", 1, 1),
    ("def g():\n    yield 1\n    yield 2\n", 1, 1),
    ("s = u'\\xe4' + '%d' % 5\nt = sorted(l, key=len)\n", 1, 1),
    ("d = dict([(1, 2)])\ns = set([1])\nr = reversed(l)\n", 1, 1),
    ("a = 1 if b else 2\n", 0, 0),
    ("with f() as g:\n    pass\n", 0, 0),
    ("try:\n    f()\nexcept ValueError as e:\n    pass\n", 0, 0),
    ("try:\n    f()\nexcept ValueError:\n    pass\nfinally:\n    g()\n", 0, 0),
    ("class A():\n    pass\n", 0, 0),
    ("x = {1, 2}\n", 0, 0),
    ("x = {a: 1 for a in b}\n", 0, 0),
    ("x = yield 1\n", 0, 0),
    ("def f():\n    x = yield 1\n", 0, 0),
    ("def f():\n    try:\n        yield 1\n    finally:\n        pass\n", 0, 0),
    ("x = f'{a}'\n", 0, 0),
    ("x = b'abc'\n", 0, 0),
    ("x = 0b11\n", 0, 0),
    ("x = 0o17\n", 0, 0),
    ("x = 1_000\n", 0, 0),
    ("def f(a, *, b): pass\n", 0, 0),
    ("def f(a: int): pass\n", 0, 0),
    ("print('a', file=f)\n", 0, 0),
    ("from . import a\n", 0, 0),
    ("@dec\nclass A:\n    pass\n", 0, 0),
    ("if (n := 1): pass\n", 0, 0),
    ("f(*a, b)\n", 0, 0),
    ("def f():\nreturn 1\n", 0, 0),
    ("x = any(l)\n", 1, 0),
    ("x = all(l)\n", 1, 0),
    ("x = '{0}'.format(1)\n", 1, 0),
    ("x = min(l, key=len)\n", 1, 0),
    ("x = 'a.b'.partition('.')\n", 1, 0),
    ("import traceback\n", 1, 0),
    ("import string\n", 1, 0),
    ("from collections import defaultdict\n", 1, 0),
    ("x = u'a'.encode('utf-8')\n", 1, 0),
    ("raise SystemExit\n", 1, 0),
    ("import sys\nsys.exit(1)\n", 1, 0),
    ("x = `1`\n", 1, 0),
    ("x = next(g)\n", 1, 0),
    ("s = 'a'.startswith(('a', 'b'))\n", 1, 0),
]
report = []
for i in range(len(SAMPLES)):
    src = SAMPLES[i][0]
    good = 1
    try:
        compile(src, 'sample', 'exec')
    except SyntaxError:
        good = 0
    if good != SAMPLES[i][1]:
        report.append('FAIL sample %d: compiler says %d: %r' % (i, good, src))
report.append('     %d samples compiled' % len(SAMPLES))
