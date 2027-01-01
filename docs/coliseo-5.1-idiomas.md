# Arena Coliseum 5.1: idiomas

- El juego está en español, inglés, francés, alemán, chino y japonés. Se cambia con los botones ES EN FR DE ZH JA del inicio o de Opciones, y la primera vez usa el idioma del equipo.
- `media/idiomas/textos.txt`: cada renglón tiene el texto en español y sus cinco traducciones, separados por tabulador. `%d` y `%s` son huecos; `{1}` y `{2}` cambian su orden.
- `media/idiomas/letras-zh.txt` y `letras-ja.txt`: letras chinas y japonesas, hechas en GitHub con la fuente libre Fusion Pixel (`tools/letras.py`, licencia en `LICENCIA-letras.txt`).
- Los nombres de las personas, el chat y los rangos (Iron a Heaven) no se traducen. Los locutores siguen en español.
- Pruebas: `ArenaAppRegression idioma:de` recorre todos los menús en un idioma y avisa qué falta o qué no cabe; `toques:3` hace lo mismo con los controles de celular.
- Los archivos nuevos de `media` deben ser png, wav, mp3, ogg, txt o md: el actualizador rechaza los demás.
