# Soccer Freaks

[English](README.md) · [Português](README.pt-BR.md)

Un juego de fut 7 para una PlayStation 2 real, escrito en C desde cero: física moderna del balón, jugadores de
caricatura y superpoderes que se pueden apagar. Corre a 60 cuadros por segundo en 480i, 480p y 720p.

![Saque inicial](docs/match.png)

## Qué trae

- **Un balón que se porta bien.** Resistencia del aire, efecto, botes, postes, red de tela y contacto con todo el cuerpo.
- **Partidos** contra la CPU en cinco niveles o contra otra persona, con faltas, tarjetas, lesiones, cambios, tres
  formaciones, tiros de esquina, tiros libres y penales.
- **Copa de 16 equipos**, de octavos a la final, con su trofeo.
- **Poderes freak**: tiro de fuego, balón fantasma, teletransporte y muro de hielo. Se apagan en
  *Opciones > Poderes > Clásico*.
- **Transmisión**: intro, alineaciones, repeticiones, reacciones de la tribuna y 17 festejos con galería.
- **32 logros**, cinco balones extra y dos equipos secretos, guardados en la memory card.
- **Español, inglés y portugués.**
- **Mods**: cambia jugadores, caras, uniformes, banderas, balón, estadios y copa sin compilar.
  Mira [docs/MODS.md](docs/MODS.md) (en inglés).

## Controles

| Botón | Con balón | Sin balón |
|---|---|---|
| Palanca izquierda | Mover y apuntar | Mover |
| Equis | Pase | Presionar |
| Triángulo | Pase al hueco | Salida del portero |
| Cuadrado | Centro | Barrida |
| Círculo | Tiro | Entrada |
| R2 | Correr | Correr |
| R1 | con círculo, tiro colocado | Presión en equipo |
| L1 | con círculo, vaselina | Cambiar de jugador |
| L1 + R1 | con círculo, tiro potente | |
| L2 | Proteger; con círculo, tiro de tres dedos | |
| Palanca derecha | Regates | |
| Select / R3 | Elegir poder / usarlo | Muro de hielo, o parar un poder rival cuando se cierra el aro |
| Cruceta | Arriba y abajo: atacar o aguantar. A los lados: formación | Igual |

## Compilar

Hace falta [ps2dev](https://github.com/ps2dev/ps2dev), `mkisofs` y
[Freak Engine](https://github.com/danielnuld/freak-engine) en una carpeta junto a esta:

```sh
git clone https://github.com/danielnuld/freak-engine
git clone https://github.com/danielnuld/soccer-freaks
cd soccer-freaks
make iso
```

La imagen del disco queda en `out/`. Funciona con cualquier cargador que acepte ISO y en PCSX2.

## Autor

Daniel Noé. Videos de este y otros proyectos de PS2 en [youtube.com/@danielnuld](https://www.youtube.com/@danielnuld).

## Aviso legal

Proyecto gratuito hecho por gusto. No se vende y no está afiliado ni respaldado por Sony, FIFA ni ninguna federación,
club o jugador. "PlayStation" y "PS2" son marcas de Sony Interactive Entertainment. Los nombres de jugadores solo los
identifican, su aspecto es una caricatura y sus números son la opinión del autor. Si eres uno de ellos o lo representas
y quieres que se quite un nombre, abre un issue y se quitará.

El código tiene [licencia MIT](LICENSE). Las letras, los movimientos y los videos de referencia tienen sus propios
autores: [CREDITS.md](CREDITS.md).
