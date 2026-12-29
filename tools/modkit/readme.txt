A MOD OF SOCCER FREAKS                                                        (en español, más abajo)

Change what you like in this folder and then run, from the repository of the game:

    python tools/modkit pack <this folder> "Soccer Freaks.iso" "My mod.iso"

- What you do not touch stays as it is in the game, and you can delete what you do not use.
- Do not change the names of the files nor the columns id and position: they say who you replace (MEX_wing1 is the first winger of the first team, even if you give it another country).
- Each team has 10: keeper, sweeper, centreback, wing1, wing2, midfielder and striker start; bench1, bench2 and bench3 are the substitutes. In players.csv you can delete the rows you do not change.
- The pictures can be larger; the program reduces them.
- In the game it is turned on and off in Options > MOD. The first line of mod.txt is its name.

FACES   faces\MEX_striker.png
  A portrait from the front, 384 x 512 or more (3 to 4). Look at guides\face.png: eyes, nose and mouth should fall on the red lines.
  The face fills the whole picture, from forehead to chin. No ears and no long hair: the hair is a separate model. The edges melt into the skin on their own.
  Even light, without strong shadows. The tone of neck and hands comes from the picture; to choose it yourself, write a colour in the column skin.
  MEX_striker_celebration.png is optional: the face shouting a goal.

KITS   kits\MEX_home.png, _away and _keeper
  512 x 256. guides\kit.png says what each part is. What you leave transparent stays as in the game.
  Do not draw the number: the game adds it. The goalkeeper has a shirt area of their own.
  If the goalkeeper looks like the other team, the game changes their colour and that match goes without their picture.

FLAGS   flags\MEX.png
  A normal, flat flag (300 x 200, for example). The game waves it and outlines it.

TEAMS   teams.csv
  Colours like #1a2b3c. If you change the picture of a kit and not its colours, they come from the picture.
  pattern: {patterns} (only without a picture of your own).

PLAYERS   players.csv
  face: 0 to {last_face}, the one of the game used without a picture (1, 4, 12, 13 and 18 wear a big beard).
  skin: {skins}; a colour like #c98a5c, or auto.
  dye (of the hair): {dyes}; or a colour.
  hair: {hair}
  Ratings from 1 to 99. For a goalkeeper they count as diving, handling, kicking, reflexes, positioning and physical.
  trait: {traits} (brick_wall is for goalkeepers)
  celebration: {celebrations}

BALL   ball.png
  The ball unrolled like a map of the world, 512 x 256. The left edge goes on at the right one.

STADIUMS   stadiums.csv and stadiums\1 to 4
  Name and colour of the grass. In each folder: board1 to board6 (advertising), sign, frieze, screen, stairs, boxes, wall, roof and seats.

TROPHY   trophy.csv and trophy_colors.csv
  The cup as on a lathe: from the bottom up, radius and height in centimetres. handles and ball: {no_yes}.


================================================================================================

UN MOD DE SOCCER FREAKS

Cambia lo que quieras de esta carpeta y luego corre, desde el repositorio del juego:

    python tools/modkit pack <esta carpeta> "Soccer Freaks.iso" "Mi mod.iso"

- Lo que no toques sigue igual que en el juego, y puedes borrar lo que no uses.
- No cambies los nombres de los archivos ni las columnas id y position: dicen a quién reemplazas (MEX_wing1 es el primer ala del primer equipo, aunque le pongas otro país).
- Cada equipo tiene 10: keeper (portero), sweeper (cierre), centreback (central), wing1 y wing2 (alas), midfielder (medio) y striker (pivote) son los titulares; bench1, bench2 y bench3, los suplentes. En players.csv puedes borrar los renglones que no cambies.
- Las imágenes pueden ser más grandes; el programa las reduce.
- En el juego se prende y se apaga en Opciones > MOD. El primer renglón de mod.txt es su nombre.
- Las carpetas con los nombres en español (jugadores.csv, caras...) también sirven.

CARAS   faces\MEX_striker.png
  Retrato de frente, de 384 x 512 o más (proporción 3 a 4). Mira guides\face.png: los ojos, la nariz y la boca deben caer en las líneas rojas.
  La cara llena todo el cuadro, de la frente a la barbilla. Sin orejas ni pelo largo: el pelo es un modelo aparte. Las orillas se funden solas con la piel.
  Luz pareja y sin sombras fuertes. El tono del cuello y las manos sale de la foto; para fijarlo tú, escribe un color en la columna skin.
  MEX_striker_celebration.png es opcional: la cara gritando gol.

UNIFORMES   kits\MEX_home.png (titular), _away (alterno) y _keeper (portero)
  512 x 256. guides\kit.png dice qué parte es cada zona. Lo que dejes transparente queda como en el juego.
  No dibujes el número: lo pone el juego. El portero usa su propia zona de playera.
  Si el portero se confunde con el rival, el juego le cambia el color y ese partido va sin su dibujo.

BANDERAS   flags\MEX.png
  Una bandera normal, plana (por ejemplo 300 x 200). El juego la ondea y le pone el marco.

EQUIPOS   teams.csv
  Colores como #1a2b3c. Si cambias el dibujo del uniforme y no los colores, salen del dibujo.
  shirt camisa, sleeve manga, shorts pantalón, socks media, trim vivo, keeper portero; away_ es el alterno.
  pattern: {patterns} (liso, rayas, franjas, banda y cuadros; solo cuenta si no hay dibujo propio).

JUGADORES   players.csv
  face: 0 a {last_face}, la cara del juego que se usa si no hay foto (1, 4, 12, 13 y 18 llevan barba grande).
  skin (piel) y dye (tinte del pelo): un número de las listas de arriba o un color como #c98a5c. skin también puede ser auto.
  hair es el peinado, trait la técnica y celebration el festejo: usa las palabras de las listas de arriba.
  pace ritmo, shot tiro, pass pase, dribble regate, defence defensa, physical físico: de 1 a 99. Para el portero cuentan como vuelo, manejo, saque, reflejos, colocación y físico.

BALÓN   ball.png
  El balón desenrollado como un mapamundi, de 512 x 256. La orilla izquierda continúa en la derecha.

ESTADIOS   stadiums.csv y stadiums\1 a 4
  Nombre y color del pasto (grass). En cada carpeta: board1 a board6 (anuncios), sign (letrero), frieze (friso), screen (pantalla), stairs (escalera), boxes (palcos), wall (muro), roof (techo) y seats (butacas).

TROFEO   trophy.csv y trophy_colors.csv
  La copa como en un torno: de abajo hacia arriba, el radio y la altura en centímetros. handles (asas) y ball (balón): {no_yes}.
