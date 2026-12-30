"""Pone la última compilación de GitHub donde la busca la Switch (rama «publicado»).
Uso: python publica.py            prepara y revisa, sin publicar
     python publica.py --publicar además la sube: las consolas la bajarán al abrir la app
"""
import hashlib, json, pathlib, re, shutil, subprocess, sys, tempfile
REPO = 'linkmastersami/juego-remoto-switch'
AQUI = pathlib.Path(__file__).resolve().parent
# (artefacto, archivo, dónde va en la SD, si pide reiniciar la consola)
PARTES = [('Nro', 'Juego-Remoto-LMG.nro', None, 0), ('Boton', 'Juego-Remoto-LMG.ovl', 'switch/.overlays/Juego-Remoto-LMG.ovl', 0),
          ('Modulo', 'exefs.nsp', 'atmosphere/contents/4E5852656D6F7465/exefs.nsp', 1)]
FUENTES_MODULO = ['Source/Host', '.github/workflows/modulo.yml']

def corre(*a, cwd=AQUI):
    return subprocess.run(a, cwd=cwd, check=True, capture_output=True, text=True, encoding='utf8').stdout.strip()

mk = (AQUI / 'Source/version.mk').read_text(encoding='utf8')
numero = int(re.search(r'LMG_NUMERO := (\d+)', mk)[1]); nombre = re.search(r'LMG_NOMBRE := (\S+)', mk)[1]
commit = corre('git', 'rev-parse', 'HEAD')
if corre('git', 'status', '--porcelain'):
    sys.exit('Hay cambios sin guardar en el repositorio.')
def corridas(flujo):
    return json.loads(corre('gh', 'run', 'list', '-R', REPO, '-w', flujo, '--json', 'databaseId,conclusion,headSha', '-L', '40'))

app = next((c for c in corridas('Compilar') if c['headSha'] == commit), None)
if not app or app['conclusion'] != 'success':
    sys.exit('La compilación de este commit no ha terminado bien.')
# El módulo tarda y casi nunca cambia: sirve el de otro commit solo si sus fuentes son idénticas.
def mismas(sha):
    return subprocess.run(['git', 'diff', '--quiet', sha, commit, '--', *FUENTES_MODULO], cwd=AQUI, capture_output=True).returncode == 0

modulo = next((c for c in corridas('Modulo') if c['conclusion'] == 'success' and mismas(c['headSha'])), None)
if not modulo:
    sys.exit('Falta compilar el módulo con estas fuentes.')
sale = AQUI / 'salida'; shutil.rmtree(sale, ignore_errors=True); (sale / f'v{numero}').mkdir(parents=True)
with tempfile.TemporaryDirectory() as t:
    for corrida, partes in ((app, ('Nro', 'Boton')), (modulo, ('Modulo',))):
        for parte in partes:
            corre('gh', 'run', 'download', str(corrida['databaseId']), '-R', REPO, '-n', parte, '-D', str(pathlib.Path(t) / parte))
    lineas = ['LMG-ACTUALIZACION 1', f'version {numero} {nombre}']
    for parte, archivo, destino, reinicia in PARTES:
        datos = (pathlib.Path(t) / parte / archivo).read_bytes()
        if archivo.endswith('.nsp'):
            assert datos[:4] == b'PFS0' and b'main.npdm' in datos[:256], 'el módulo no es válido'
        else:
            assert datos[0x10:0x14] == b'NRO0', archivo + ' no es un programa de Switch'
        assert not archivo.endswith('.ovl') or datos[-4:] == b'ULTR', 'falta la firma de Ultrahand'
        (sale / f'v{numero}' / archivo).write_bytes(datos)
        sha = hashlib.sha256(datos).hexdigest()
        lineas.append(f'archivo {sha} {len(datos)} v{numero}/{archivo} {destino} {reinicia}' if destino else f'app {sha} {len(datos)} v{numero}/{archivo}')
(sale / 'version.txt').write_text('\n'.join(lineas) + '\n', encoding='utf8', newline='\n')
print('\n'.join(lineas))
if '--publicar' not in sys.argv:
    sys.exit(0)
with tempfile.TemporaryDirectory() as t:
    g = lambda *a: corre('git', *a, cwd=t)
    g('init', '-q', '-b', 'publicado'); g('config', 'core.autocrlf', 'false')
    for k in ('user.name', 'user.email'):
        g('config', k, corre('git', 'config', k))
    g('remote', 'add', 'origin', f'https://github.com/{REPO}.git')
    if corre('git', 'ls-remote', '--heads', 'origin', 'publicado'):
        g('fetch', '-q', '--depth', '1', 'origin', 'publicado'); g('reset', '-q', '--hard', 'FETCH_HEAD')
        viejo = int(re.search(r'^version (\d+)', (pathlib.Path(t) / 'version.txt').read_text(encoding='utf8'), re.M)[1])
        if numero <= viejo:
            sys.exit(f'La versión {viejo} ya está publicada: sube LMG_NUMERO.')
    shutil.copytree(sale, t, dirs_exist_ok=True)
    (pathlib.Path(t) / 'README.md').write_text(f'Archivos que baja Juego Remoto - Link Master Games. Código de la versión {numero}: https://github.com/{REPO}/tree/{commit}\n', encoding='utf8')
    g('add', '-A'); g('commit', '-q', '-m', f'Versión {nombre}'); g('push', '-q', 'origin', 'publicado')
print('Publicada', nombre)
