"""Compila las funciones reales de Viewers.c que reparten la imagen, y las corre con pantallas imitadas (fila.c).
Primero con el código de la 1.1.0, donde tiene que salir la falla; después con el de ahora."""
import pathlib, re, subprocess, sys, tempfile
AQUI = pathlib.Path(__file__).resolve().parent
RUTA = 'Source/Host/source/modes/Viewers.c'
VIEJO = '5704702f875a5d2f48d5f4c5d37fef77ebf9ec3b'  # 1.1.0

def funcion(t, firma):
    i = t.index('\n' + firma) + 1
    return t[i:t.index('\n}\n', i) + 3]
def prueba(t, nombre, dir):
    t = t.replace('\r\n', '\n')
    fila = t[t.index('typedef struct\n{\n    u32 size; // ring'):t.index('// Drops everything queued before')]
    fila = fila.replace('#pragma GCC', '//')
    estado = '\n'.join(re.findall(r'^static (?:u64|u32) g_video(?:Ticket|Wait|Resync)[^\n]*', t, re.M))
    partes = [funcion(t, f) for f in ('bool Viewers_VideoSubmit(const', 'bool Viewers_VideoWaitDelivery(void)', 'bool Viewers_NextVideo(Viewer', 'void Viewers_WebVideoSent(')]
    base = (AQUI / 'fila.c').read_text(encoding='utf8')
    c = pathlib.Path(dir) / (nombre + '.c')
    c.write_text(base.replace('//FILA//', fila).replace('//ESTADO//', estado).replace('//FUNCIONES//', '\n'.join(partes)), encoding='utf8')
    sale = c.with_suffix('')
    subprocess.run(['gcc', '-std=gnu11', '-O1', '-Wall', '-Wno-unused', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-I', str(AQUI / '../Source/Host/source/modes'), '-o', str(sale), str(c)], check=True)
    return subprocess.run([str(sale), nombre]).returncode

subprocess.run(['git', 'fetch', '-q', '--depth', '1', 'origin', VIEJO], cwd=AQUI, check=True)
viejo = subprocess.run(['git', 'show', f'{VIEJO}:{RUTA}'], cwd=AQUI, check=True, capture_output=True).stdout.decode()
with tempfile.TemporaryDirectory() as d:
    a = prueba(viejo, 'antes', d)
    b = prueba((AQUI / '..' / RUTA).read_bytes().decode(), 'ahora', d)
print('fila:', 'todo bien' if not (a or b) else 'MAL')
sys.exit(a or b)
