#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
make clean
make
rm -f prueba.vfs *.orig.bin *.out.bin
./vfs formatear prueba.vfs 8 -f
python3 - <<'PY'
from pathlib import Path
for name, size in [('pequeno', 7 * 1024 + 13), ('mediano', 50 * 1024 + 29), ('grande', 600 * 1024 + 317), ('vacio', 0)]:
    data = bytes((i * 37 + 11) % 256 for i in range(size))
    Path(name + '.orig.bin').write_bytes(data)
PY
for tipo in pequeno mediano grande vacio; do
  ./vfs copiar rv prueba.vfs "$tipo.orig.bin" "$tipo.bin"
  ./vfs copiar vr prueba.vfs "$tipo.bin" "$tipo.out.bin"
  cmp "$tipo.orig.bin" "$tipo.out.bin"
  echo "SHA-256 $tipo:"
  sha256sum "$tipo.orig.bin" "$tipo.out.bin"
done
./vfs listar prueba.vfs
for tipo in pequeno mediano grande vacio; do ./vfs borrar prueba.vfs "$tipo.bin"; done
./vfs listar prueba.vfs
rm -f prueba.vfs *.orig.bin *.out.bin
printf '\nTodas las pruebas terminaron correctamente.\n'
