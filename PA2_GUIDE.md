# PA2 — Mario Gonzalez

## Qué contiene

Implementación sobre el commit de PA1 `41cabb8`:
- `getprocs()`, `getpriority()` y `setpriority()`.
- `ps`: PID, estado, memoria, edad RUNNABLE, prioridad, CPU, PPID y nombre.
- Prioridad base 0..49; init empieza en 0; fork hereda y exec conserva prioridad.
- Round-robin original o scheduler por prioridad, elegidos en `kernel/param.h`.
- Aging: prioridad efectiva = min(99, prioridad base + ticks esperando / AGING_TICKS).
- `pexec`, `prioritytest`, `schedtest`.
- Extra: `getpriority` y `setpriority` como comandos internos del shell.

Los cambios de PA1 se conservan. El parche no cambia tu reporte de PA1.
Las pruebas incluidas se ejecutaron en el entorno de ChatGPT, no en tu computadora.

## 1. Aplicar en tu Ubuntu/WSL

Extrae este ZIP en una carpeta de Windows. Copia `pa2-changes.patch` a tu
carpeta `xv6-riscv` (puedes abrirla desde Ubuntu con `explorer.exe .`).

En Ubuntu, con QEMU cerrado:

```bash
cd ~/xv6-riscv
git switch pa1-syscalls
git status
```

Si aparecen cambios en archivos del código, consérvalos con un commit antes de
continuar. No uses reset/restore para borrarlos. El parche sin seguimiento no
impide cambiar de rama. El PDF de PA1, si ya está committed, se conserva.

```bash
git switch -c pa2
git apply --check pa2-changes.patch
git apply pa2-changes.patch
make clean
make qemu
```

`git apply --check` sin salida significa que la comprobación pasó.
Si ya existe la rama `pa2`, usa `git switch pa2`, no la borres.
Si el parche no aplica o hay modificaciones propias, detente y revisa el error;
no fuerces la aplicación. Está construido contra el código de PA1 de `41cabb8`,
y es compatible con el commit posterior que agregó solamente el PDF.

## 2. Prueba inicial dentro de xv6

```sh
ps
prioritytest
pexec 12 ps
getpriority
setpriority 30
getpriority
ps
setpriority 0
schedtest order
schedtest equal
schedtest aging
time sleep 10
```

`prioritytest` debe terminar con `ALL PASS`. `pexec 12 ps` debe mostrar prioridad
12 en pexec y su hijo ps. Los comandos internos cambian la prioridad del shell;
no requieren ejecutables getpriority/setpriority en UPROGS.

Pruebas de errores (no deben cambiar la prioridad válida anterior):

```sh
setpriority 50
setpriority -1
getpriority
pexec 50 ps
pexec abc ps
pexec 10 no_such_command
```

Los builtins admiten comandos standalone: no usar pipes, redirecciones o `&`
con `setpriority`/`getpriority`. `pexec` sí puede usarse en segundo plano.

## 3. Comparar los tres schedulers

Salir de QEMU: Ctrl+A, soltar, X. Edita estos defines en `kernel/param.h`.

| Configuración | SCHED_POLICY | SCHED_AGING |
|---|---|---|
| Round-robin | SCHED_RR | 0 |
| Prioridad sin aging | SCHED_PRIORITY | 0 |
| Prioridad con aging (entrega por defecto) | SCHED_PRIORITY | 1 |

Después de cada cambio, desde Ubuntu:

```bash
make clean
make qemu
```

Mantén `CPUS := 1`. El Makefile rechaza otro valor porque la sincronización de
la selección y del reloj se diseñó para la configuración solicitada.

Dentro de xv6 ejecuta, idealmente tres veces por configuración:

```sh
schedtest order
schedtest equal
schedtest aging
```

- `order`: tres trabajos de 3 ticks de CPU, prioridades 0, 10 y 20.
  Sin aging debe completar primero el de prioridad 20, luego 10 y luego 0.
- `equal`: tres trabajos de la misma prioridad y tamaño. Comprueba que los
  empates no dejen siempre corriendo el mismo proceso.
- `aging`: trabajo corto prioridad 0 (3 ticks CPU) contra trabajo largo
  prioridad 10 (65 ticks CPU). Aging permite al de prioridad 0 progresar antes
  de que termine el de prioridad 10.

Response = primer trabajo ejecutado después de abrir la barrera - liberación.
Turnaround = trabajo completado - liberación. Los tiempos son ticks de xv6.
La tabla muestra orden de finalización; job identifica al trabajo original.
La preparación/fork se excluye mediante pipes y una barrera de liberación.
El trabajo consulta periódicamente su contador CPU y no duerme; esa consulta
forma parte del costo de CPU en todas las configuraciones. La medición termina
al completar el trabajo, antes de escribir el resultado y exit (no es una
marca exacta del instante de exit). Las medias se calculan entre los trabajos.
No se debe afirmar que aging siempre mejora todas las medias: puede aumentar
el turnaround del trabajo de prioridad alta a cambio de reducir la espera del bajo.

## 4. Captura de edad para Task 3

Con prioridad + aging, cambia la prioridad del shell para que responda pronto:

```sh
setpriority 49
pexec 0 matmul &; pexec 20 matmul &
sleep 3
ps
```

Captura `ps` mientras quede trabajo activo. Solo filas RUNNABLE muestran edad;
las demás muestran `-`. `age` mide espera desde la última transición a RUNNABLE,
no tiempo desde que nació el proceso. Repite `ps` si los cálculos ya terminaron.
Espera a que ambos matmul terminen y restaura:

```sh
setpriority 0
```

## 5. Extra credit: respuesta de trabajo interactivo

Con el scheduler por prioridad + aging:

```sh
setpriority 0
schedtest interactive
setpriority 30
schedtest interactive
getpriority
ps
setpriority 0
```

`interactive` representa una solicitud corta de 1 tick CPU con la prioridad
heredada del shell, compitiendo con trabajo prioridad 20 de 30 ticks CPU.
Compara la columna response del job 0. Es un proxy controlado de respuesta
interactiva, no una medición de latencia de teclado.

## 6. Texto del reporte y screenshots

`PA2_REPORT_NOTES.md` contiene texto en inglés por sección, resultados reales
del entorno de pruebas, y sugerencias de capturas. Adáptalo a tus ejecuciones:
no atribuyas las pruebas del entorno de ChatGPT a tu computadora.
La reflexión personal y la fecha de entrega deben corresponder a tu experiencia.
Incluye el reconocimiento detallado del uso de IA.

## 7. Guardar y subir

Después de revisar y probar, desde Ubuntu (fuera de QEMU):

```bash
git diff --check
git add Makefile kernel user tests PA2_GUIDE.md PA2_REPORT_NOTES.md pa2-results
git commit -m "Implement PA2 priority scheduler with aging and tests"
git push -u origin pa2
```

Agrega después tu reporte final PDF con su nombre entre comillas, commit y push.
Entrega en Teams el URL https://github.com/Mario04992/xv6-riscv e identifica la
rama `pa2`. Comprueba el acceso del instructor y TA. Ni el push remoto, ni Teams,
ni el reporte personal final se han realizado automáticamente en este paquete.

## Pruebas automatizadas opcionales

Con el toolchain de xv6, QEMU y el paquete Python `pexpect` disponibles:

```bash
python3 tests/run_pa2.py
```

El script compila las tres políticas, ejecuta las pruebas, guarda logs/JSON,
y restaura y recompila la configuración original. No lo ejecutes junto con
otra instancia de QEMU usando el mismo fs.img. Los cambios de política son
solo de compilación; no hay una syscall para cambiar de scheduler en ejecución.

## Archivos principales para la demo

- `kernel/param.h`: política, aging, rangos.
- `kernel/proc.h`: priority/readytime.
- `kernel/proc.c`: cinco transiciones a RUNNABLE, fork, scheduler y syscalls internas.
- `kernel/pstat.h`: enum compartido, pstat y rusage de PA1.
- `kernel/syscall.h`, `kernel/syscall.c`, `kernel/sysproc.c`: conexión de syscalls.
- `kernel/defs.h`, `user/user.h`, `user/usys.pl`: declaraciones y stubs.
- `user/ps.c`, `user/pexec.c`: comandos dados, adaptados y con validación.
- `user/sh.c`: comandos internos de prioridad.
- `user/prioritytest.c`, `user/schedtest.c`: pruebas y mediciones.
