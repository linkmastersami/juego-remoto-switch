"""La vía rápida que abre tarde, con el código real de los dos lados (UdpmVideo.c del módulo; StreamLoop.inc y UdpVideoSession.cpp de la app)
por sockets de verdad en esta computadora. Los sockets UDP del módulo se quedan sordos un rato, como le pasó a la consola de Samuel."""
import pathlib, subprocess, sys, tempfile
A = pathlib.Path(__file__).resolve().parent
H, N = A / '../Source/Host/source', A / '../Source/Nro/source'
lee = lambda p: p.read_bytes().decode('utf8').replace('\r\n', '\n')
with tempfile.TemporaryDirectory() as d:
    d = pathlib.Path(d)
    h = d / 'h/modes'
    h.mkdir(parents=True)
    t = lee(H / 'modes/UdpmVideo.c')
    casa = '(peerIp >> 24) == 10 ||'
    assert t.count(casa) == 1
    (h / 'UdpmVideo.c').write_text(t.replace(casa, '(peerIp >> 24) == 127 ||').replace('#define RETRY_US 60000000ULL', '#define RETRY_US 8000000ULL'), encoding='utf8')
    (h / 'UdpmVideo.h').write_text(lee(H / 'modes/UdpmVideo.h'), encoding='utf8')
    for n in ('modes/modes.h', 'modes/Directo.h', 'core.h', 'net/sockets.h', 'nxrp_video.h', 'switch.h'):
        (d / 'h' / n).parent.mkdir(exist_ok=True)
        (d / 'h' / n).write_text('#pragma once\n#include "%s"\n' % (A / 'via_rapida_switch.h').as_posix(), encoding='utf8')
    for n in ('net/udpm_control.h', 'net/udp_nat.h', 'udpm/udpm_sender.h', 'udpm/udpm_sender.c', 'udpm/udpm_fec.h', 'udpm/udpm_fec.c', 'udpm/udpm_proto.h', 'udpm/udpm_proto.c'):
        (d / 'h' / n).parent.mkdir(exist_ok=True)
        (d / 'h' / n).write_text(lee(H / n), encoding='utf8')
    san = ['-g', '-O1', '-w', '-fsanitize=address,undefined', '-fno-sanitize-recover=all']
    objs = []
    fuentes = [d / 'h/modes/UdpmVideo.c', *(d / 'h/udpm').glob('*.c'), A / 'via_rapida_sala.c']
    for i, f in enumerate(fuentes):
        o = d / f'h{i}.o'
        subprocess.run(['gcc', '-std=gnu11', '-D_GNU_SOURCE', *san, '-I', str(d / 'h'), '-c', '-o', str(o), str(f)], check=True)
        objs.append(str(o))
    # los dos lados traen funciones con el mismo nombre: de la sala solo se ve la entrada
    subprocess.run(['ld', '-r', '-o', str(d / 'sala.o'), *objs], check=True)
    subprocess.run(['objcopy', '-G', 'Sala', str(d / 'sala.o')], check=True)
    objs = [str(d / 'sala.o')]
    for i, f in enumerate((N / 'udpm').glob('*.c')):
        o = d / f'n{i}.o'
        subprocess.run(['gcc', '-std=gnu11', *san, '-c', '-o', str(o), str(f)], check=True)
        objs.append(str(o))
    ciclo = lee(N / 'Network/StreamLoop.inc')
    assert ciclo.count('AskFor = 60000000') == 1
    (d / 'StreamLoop.inc').write_text(ciclo.replace('AskFor = 60000000', 'AskFor = 8000000'), encoding='utf8')
    subprocess.run(['g++', '-std=c++17', *san, '-I', str(d), '-I', str(N / 'Network'), '-o', str(d / 'p'), str(A / 'via_rapida.cpp'), str(N / 'Network/UdpVideoSession.cpp'), *objs, '-lpthread', '-lm'], check=True)
    # el puerto del módulo es fijo: uno por uno
    malos = [c for c in ('normal', 'tarde', 'nunca') if subprocess.run([str(d / 'p'), c], timeout=60).returncode]
print('via_rapida:', 'MAL ' + ' '.join(malos) if malos else 'todo bien')
sys.exit(bool(malos))
