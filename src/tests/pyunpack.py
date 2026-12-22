"""Unpacks the game's own script files (python/**.pyo, newest archive wins) for tests outside the game; reads the .sdf files only.
   python -I tests/pyunpack.py "<game folder>" <outdir>       (outdir must not be part of a release: third-party code)"""
import glob, os, re, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools'))
import sdf

game, out = sys.argv[1], sys.argv[2]
best = {}
for arc in glob.glob(os.path.join(game, '*.sdf')):
    order = int(re.search(r'(\d+)\.sdf$', arc, re.I).group(1))
    for e in sdf.parse(arc):
        p = e['path'].lower()
        if p.startswith('python/') and p.endswith('.pyo') and order >= best.get(p, (-1,))[0]:
            best[p] = (order, arc, e)
for p, (order, arc, e) in best.items():
    f = os.path.join(out, p[len('python/'):])
    os.makedirs(os.path.dirname(f), exist_ok=True)
    with open(f, 'wb') as h:
        h.write(sdf.extract(arc, e))
print(len(best), 'files')
