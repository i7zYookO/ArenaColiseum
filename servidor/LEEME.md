# Servidor público de Arena Coliseum

Un programa de Linux sin ventana. Lleva muchas salas a la vez por el puerto UDP 7777.

## Lo que hace YookO

1. Crear la cuenta en Vultr y poner la tarjeta. El cobro es mensual hasta que se borre el servidor.
2. **Deploy New Server**: Cloud Compute, ciudad **Mexico City**, sistema **Ubuntu 24.04**, el plan de 1 núcleo, 1 GB de memoria y 1 TB de tráfico. Sin respaldos automáticos: el servidor no guarda nada.
3. Pasar la dirección IP que aparece. La contraseña no se manda por chat.

## Instalar

1. En GitHub: **Actions**, **Servidor**, la última corrida en verde, bajar `ArenaServidor-linux` y descomprimirlo.
2. Desde PowerShell, en la carpeta que la contiene (pide la contraseña de Vultr):

   `scp -r ArenaServidor-linux root@LA_IP:/root/arena`

   `ssh root@LA_IP "bash /root/arena/instalar.sh"`

3. Probar antes de avisar a nadie: escribir `LA_IP` en un archivo `servidor.txt` dentro de la carpeta de datos del juego y abrir **En línea**. Ya aparece **Buscar partida**.
4. Para todos: poner la IP en `kPublicServer` (`src/app/Coliseum.cpp`) y publicar versión.

Actualizar es repetir el paso 2. Quien esté jugando ve "El servidor se está reiniciando".

## Cuidarlo

- Ver qué pasa: `journalctl -u arena -f`. Cada minuto dice personas, partidas, trabajo y tráfico; también salen los reportes de jugadores.
- Si "pausa mayor" pasa seguido de 100 ms, bajar `--personas` en `/etc/systemd/system/arena.service`.
- Cada red puede tener 4 conexiones (`--por-red`). Hay operadoras de celular que juntan a mucha gente en una sola IP: si se quejan, subirlo.
- Todos deben tener la misma versión que el servidor. Al cambiar `PROTOCOL_VERSION`, publicar el juego y actualizar el servidor el mismo día.

## Probar en casa

`cmake -S servidor -B build-servidor && cmake --build build-servidor`, abrir `ArenaServidor` y poner `127.0.0.1` en `servidor.txt`.
