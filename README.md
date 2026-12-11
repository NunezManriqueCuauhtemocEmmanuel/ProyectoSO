# Sistema de Archivos Virtual (VFS) basado en nodos-i

Implementación en C para la especificación de Sistemas Operativos (ESCOM-IPN).

## Compilar

```bash
make
```

## Comandos

```bash
./vfs formatear sistema.vfs 8
./vfs formatear sistema.vfs 8 -f
./vfs copiar rv sistema.vfs ./documento.pdf documento.pdf
./vfs copiar vr sistema.vfs documento.pdf ./copia_documento.pdf
./vfs borrar sistema.vfs documento.pdf
./vfs listar sistema.vfs
```

`rv` significa Real -> Virtual; `vr` significa Virtual -> Real.

## Pruebas

```bash
./prueba.sh
```

## Diseño del inodo de 64 bytes

El fragmento del profesor presenta una contradicción aritmética: los campos declarados como `uint8_t estado`, `uint8_t reservado[3]`, `uint32_t tam_bytes`, `uint32_t bloques_datos`, `int64_t fecha_creacion` y 12 apuntadores de 32 bits suman 68 bytes antes de considerar alineación; con la alineación habitual de GCC, la estructura alcanza 72 bytes. No es posible conservar literalmente todos esos campos y tipos en 64 bytes.

Para respetar el requisito de 64 bytes y conservar los cuatro datos lógicos, esta implementación usa un primer grupo de 32 bits dividido en dos campos de bits: `estado` ocupa 8 bits y `bloques_datos` ocupa 24 bits. El contador admite hasta 16,777,215 bloques, superior al máximo direccionable por un inodo (65,802). Los campos `tam_bytes`, `fecha_creacion` y los 12 apuntadores conservan sus tamaños. La estructura resultante mide exactamente 64 bytes con GCC, por lo que caben 16 inodos por bloque. La distribución de campos de bits depende de la implementación del compilador; el proyecto está dirigido a GCC/Linux, tal como permite el enunciado.

Esta solución conserva la información y el tamaño de disco solicitados, pero no reproduce literalmente el `struct` escrito en el mensaje del profesor. Conviene mostrarle esta incompatibilidad y la solución antes de la entrega.

## Organización del disco

- Bloque 0: superbloque.
- Bloque 1: bitmap de nodos-i.
- Bloques siguientes: bitmap de datos.
- 8 bloques: tabla de 128 nodos-i de 64 bytes.
- 4 bloques: directorio raíz plano de 128 entradas de 32 bytes.
- Resto: área de datos y bloques de índices.

Los apuntadores almacenan números de bloque físicos absolutos; cero indica apuntador no asignado. Los mapas de bits de datos indexan bloques relativos al inicio del área de datos.
