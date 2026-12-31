"""Mide un enlace imitado con el código real: las cartas y el túnel del módulo (Directo.c) contra la medición de la app (Medicion.cpp),
por UDP de verdad en esta computadora, con un retraso y unas pérdidas que ya se conocen. El cifrado y el sistema son de mentira."""
import pathlib, subprocess, sys, tempfile
AQUI = pathlib.Path(__file__).resolve().parent
MOD = AQUI / '../Source/Host/source/modes'
RED = AQUI / '../Source/Nro/source/Network'
def lee(p):
    return p.read_bytes().decode('utf8').replace('\r\n', '\n')
def tramo(t, a, b):
    i = t.index(a)
    return t[i:t.index(b, i)]
def funcion(t, firma):
    i = t.index('\n' + firma) + 1
    return t[i:t.index('\n}\n', i) + 3]
directo = lee(MOD / 'Directo.c')
real = '\n'.join([
    tramo(directo, 'static u64 AhoraUs(void)', '// ================================================================ letters'),
    tramo(directo, '#define ENTRADAS 8', '// ================================================================ guests'),
    tramo(directo, 'enum\n{\n    Toca = 1,', 'static bool Cabe('),
    funcion(directo, 'static void Mide(Tunel *t, Viewer *v)')])
corto = lee(MOD / 'MedidaWire.h').replace('MEDIDA_SEGUNDOS 30', 'MEDIDA_SEGUNDOS 6')
assert 'MEDIDA_SEGUNDOS 6' in corto
with tempfile.TemporaryDirectory() as d:
    d = pathlib.Path(d)
    (d / 'red').mkdir(); (d / 'HostProtocol').mkdir()
    (d / 'HostProtocol/MedidaWire.h').write_text(corto, encoding='utf8')
    (d / 'sala.c').write_text(lee(AQUI / 'enlace_sala.c').replace('//REAL//', real), encoding='utf8')
    for n in ('Medicion.cpp', 'Medicion.hpp', 'Medida.hpp'):
        (d / 'red' / n).write_text(lee(RED / n), encoding='utf8')
    (d / 'red/Directo.hpp').write_text(lee(AQUI / 'enlace_tunel.hpp'), encoding='utf8')
    (d / 'switch.h').write_text('#pragma once\n#define CUR_THREAD_HANDLE 0\ninline int svcSetThreadPriority(int, int) { return 0; }\n', encoding='utf8')
    san = ['-g', '-O1', '-Wall', '-Wextra', '-Wno-unused', '-Wno-sign-compare', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-I', str(d)]
    subprocess.run(['gcc', '-std=gnu11', *san, '-c', '-o', str(d / 'sala.o'), str(d / 'sala.c')], check=True)
    subprocess.run(['g++', '-std=c++17', *san, '-I', str(d / 'red'), '-o', str(d / 'p'), str(AQUI / 'enlace.cpp'), str(d / 'red/Medicion.cpp'), str(d / 'sala.o'), '-lpthread', '-lm'], check=True)
    # cada caso en su propio proceso, a la vez
    casos = {c: subprocess.Popen([str(d / 'p'), c]) for c in ('parejo', 'pierde', 'vieja', 'corte', 'normal', 'carta')}
    malos = [c for c, p in casos.items() if p.wait(timeout=90)]
print('enlace:', 'MAL ' + ' '.join(malos) if malos else 'todo bien')
sys.exit(bool(malos))
