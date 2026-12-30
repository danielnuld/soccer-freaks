// Languages, the table of controls, and clips that only play while they are on screen.
const T = {
  es: {
    lead: 'Un juego de futbol nuevo para la PlayStation 2. Siete contra siete, con superpoderes.', get: 'Descargar el juego', getnote: 'Gratis, un archivo ISO para una PS2 real o PCSX2',
    powers: 'Llena la barra, elige un poder y suéltalo', fire: 'Tiro de fuego', fire_: 'Tumba a quien se cruce.', ghost: 'Balón fantasma', ghost_: 'Salen tres balones. Solo uno es real.', tele: 'Teletransporte', tele_: 'Aparece detrás del defensa.', ice: 'Muro de hielo', ice_: 'Cierra tu portería un momento.',
    classic: 'Tu rival puede parar un poder si aprieta R3 justo cuando se cierra el aro. Y si solo quieres futbol, el modo Clásico los apaga todos.',
    ball: 'El balón va por su cuenta', ball_1: 'Nunca está pegado al pie. Tiene su propia velocidad y su efecto, y se mueve 240 veces por segundo. Hace curva, cae de golpe, tiembla cuando le pegas fuerte y sin efecto, y la red lo atrapa justo donde cae.', ball_2: 'Los jugadores corren y tiran con captura de movimiento real. Los porteros se lanzan, atrapan y desvían. Todo a 60 cuadros por segundo, en 480i, 480p o 720p.',
    party: 'Diecisiete formas de festejar', c_siu: 'El que todos conocen', c_shirt: 'Sin camiseta y sin amarilla', c_lotus: 'Meditación', c_ring: 'Un aro de cebolla en las papas', c_peace: 'No más a la guerra, por favor', c_kicks: 'La patadita',
    more: 'Hay una copa por ganar', m1: 'Dieciséis países, tandas de penales y trofeo', m2: 'Cinco niveles de dificultad, o alguien con el segundo control', m3: 'Dos equipos secretos: las leyendas y las estrellas de hoy', m4: '32 logros que se guardan en tu memory card y desbloquean balones', m5: 'Formaciones, cambios, lesiones, tarjetas y repeticiones', m6: 'Español, inglés y portugués', m7: 'Mods: tus propias caras, uniformes, estadios y copa, sin programar',
    play: 'Cómo jugarlo', p1: 'Descarga el ISO.', p2: 'Cópialo a la carpeta DVD de tu SD, USB o disco duro.', p3: 'Ábrelo con tu cargador. Se probó en una consola real con <a href="https://danielnuld.github.io/nuld/">NULD</a>. También corre en PCSX2.', p4: 'Elige 720p en Opciones si tu tele acepta video por componentes.', controls: 'Controles', k0: 'Botón', k1: 'Con balón', k2: 'Sin balón',
    engine: 'Haz tu propio juego de PS2', engine_: 'La parte de este juego que no sabe nada de futbol es un proyecto aparte: Freak Engine. Personajes animados, sonido, controles, guardado en memory card y creación de la ISO, en C, con documentación y un ejemplo pequeño.', l_engine: 'Freak Engine en GitHub', l_game: 'El código del juego', l_mods: 'Cómo hacer un mod',
    by: 'Hecho por Daniel Noé.', yt: 'Más proyectos de PS2 en YouTube', legal: 'Proyecto gratuito hecho por gusto. No se vende y no está afiliado ni respaldado por Sony, FIFA ni ninguna federación, club o jugador. PlayStation y PS2 son marcas de Sony Interactive Entertainment.', credits: 'Créditos y fuentes de los movimientos',
  },
  pt: {
    lead: 'Um novo jogo de futebol para o PlayStation 2. Sete contra sete, com superpoderes.', get: 'Baixar o jogo', getnote: 'Grátis, um arquivo ISO para um PS2 real ou PCSX2',
    powers: 'Encha a barra, escolha um poder e solte', fire: 'Chute de fogo', fire_: 'Derruba quem estiver no caminho.', ghost: 'Bola fantasma', ghost_: 'Saem três bolas. Só uma é real.', tele: 'Teletransporte', tele_: 'Apareça atrás do zagueiro.', ice: 'Muro de gelo', ice_: 'Feche o seu gol por um momento.',
    classic: 'O rival pode parar um poder se apertar R3 bem na hora em que o anel fecha. E se você só quer futebol, o modo Clássico desliga todos.',
    ball: 'A bola tem vida própria', ball_1: 'Ela nunca fica colada no pé. Tem velocidade e efeito próprios, e se move 240 vezes por segundo. Faz curva, cai de repente, treme quando você chuta forte e sem efeito, e a rede a segura onde ela bate.', ball_2: 'Os jogadores correm e chutam com captura de movimento real. Os goleiros saltam, agarram e espalmam. Tudo a 60 quadros por segundo, em 480i, 480p ou 720p.',
    party: 'Dezessete jeitos de comemorar', c_siu: 'A que todo mundo conhece', c_shirt: 'Sem camisa e sem amarelo', c_lotus: 'Meditação', c_ring: 'Um anel de cebola nas batatas', c_peace: 'Chega de guerra, por favor', c_kicks: 'A dança dos chutes',
    more: 'Há uma copa para ganhar', m1: 'Dezesseis países, disputas de pênaltis e troféu', m2: 'Cinco níveis de dificuldade, ou alguém no segundo controle', m3: 'Dois times secretos: as lendas e as estrelas de hoje', m4: '32 troféus salvos no memory card, que liberam bolas novas', m5: 'Formações, substituições, lesões, cartões e replays', m6: 'Português, inglês e espanhol', m7: 'Mods: seus próprios rostos, uniformes, estádios e taça, sem programar',
    play: 'Como jogar', p1: 'Baixe o ISO.', p2: 'Copie para a pasta DVD do seu SD, USB ou HD.', p3: 'Abra pelo seu loader. Foi testado em um console real com o <a href="https://danielnuld.github.io/nuld/">NULD</a>. Também roda no PCSX2.', p4: 'Escolha 720p em Opções se a sua TV aceita vídeo componente.', controls: 'Controles', k0: 'Botão', k1: 'Com a bola', k2: 'Sem a bola',
    engine: 'Faça o seu jogo de PS2', engine_: 'A parte deste jogo que não sabe nada de futebol é um projeto à parte: Freak Engine. Personagens animados, som, controles, memory card e criação do ISO, em C, com documentação e um exemplo pequeno.', l_engine: 'Freak Engine no GitHub', l_game: 'O código do jogo', l_mods: 'Como fazer um mod',
    by: 'Feito por Daniel Noé.', yt: 'Mais projetos de PS2 no YouTube', legal: 'Projeto gratuito de fã. Não é vendido e não é afiliado nem endossado por Sony, FIFA, federações, clubes ou jogadores. PlayStation e PS2 são marcas da Sony Interactive Entertainment.', credits: 'Créditos e fontes dos movimentos',
  },
};
const KEYS = {
  en: [['Left stick', 'Move and aim', 'Move'], ['Cross', 'Pass', 'Press'], ['Triangle', 'Through ball', 'Rush the goalkeeper'], ['Square', 'Cross', 'Slide tackle'], ['Circle', 'Shoot', 'Standing tackle'], ['R2', 'Sprint', 'Sprint'], ['R1', 'With circle, finesse shot', 'Team press'], ['L1', 'With circle, chip shot', 'Switch player'], ['L1 + R1', 'With circle, power shot', ''], ['L2', 'Shield; with circle, outside of the foot', ''], ['Right stick', 'Skill moves', ''], ['Select, R3', 'Choose a power, use it', 'Ice wall, or stop a power'], ['D-pad', 'Style and formation', 'Style and formation']],
  es: [['Palanca izquierda', 'Mover y apuntar', 'Mover'], ['Equis', 'Pase', 'Presionar'], ['Triángulo', 'Pase al hueco', 'Salida del portero'], ['Cuadrado', 'Centro', 'Barrida'], ['Círculo', 'Tiro', 'Entrada'], ['R2', 'Correr', 'Correr'], ['R1', 'Con círculo, tiro colocado', 'Presión en equipo'], ['L1', 'Con círculo, vaselina', 'Cambiar de jugador'], ['L1 + R1', 'Con círculo, tiro potente', ''], ['L2', 'Proteger; con círculo, tres dedos', ''], ['Palanca derecha', 'Regates', ''], ['Select, R3', 'Elegir poder, usarlo', 'Muro de hielo, o parar un poder'], ['Cruceta', 'Estilo y formación', 'Estilo y formación']],
  pt: [['Analógico esquerdo', 'Mover e mirar', 'Mover'], ['Xis', 'Passe', 'Pressionar'], ['Triângulo', 'Passe em profundidade', 'Saída do goleiro'], ['Quadrado', 'Cruzamento', 'Carrinho'], ['Círculo', 'Chute', 'Desarme'], ['R2', 'Correr', 'Correr'], ['R1', 'Com círculo, chute colocado', 'Pressão em equipe'], ['L1', 'Com círculo, cavadinha', 'Trocar de jogador'], ['L1 + R1', 'Com círculo, chute forte', ''], ['L2', 'Proteger; com círculo, três dedos', ''], ['Analógico direito', 'Dribles', ''], ['Select, R3', 'Escolher poder, usar', 'Muro de gelo, ou parar um poder'], ['Direcional', 'Estilo e formação', 'Estilo e formação']],
};
const texts = [...document.querySelectorAll('[data-t]')];
T.en = Object.fromEntries(texts.map(e => [e.dataset.t, e.innerHTML]));
function speak(lang) {
  document.documentElement.lang = lang;
  for (const e of texts) e.innerHTML = T[lang][e.dataset.t];
  document.getElementById('keys').innerHTML = KEYS[lang].map(r => '<tr>' + r.map(c => `<td>${c}</td>`).join('') + '</tr>').join('');
  for (const b of document.querySelectorAll('[data-lang]')) b.setAttribute('aria-pressed', b.dataset.lang === lang);
}
for (const b of document.querySelectorAll('[data-lang]')) b.onclick = () => { speak(b.dataset.lang); try { localStorage.lang = b.dataset.lang; } catch {} };
let chosen; try { chosen = localStorage.lang; } catch {}
chosen ||= new URLSearchParams(location.search).get('lang') || navigator.language.slice(0, 2);
speak(T[chosen] ? chosen : 'en');

const still = matchMedia('(prefers-reduced-motion: reduce)').matches;
const seen = new IntersectionObserver(list => {
  for (const { target: v, isIntersecting } of list) {
    if (isIntersecting && !v.src) v.src = v.dataset.src;
    if (still) v.controls = true; else if (isIntersecting) v.play().catch(() => {}); else v.pause();
  }
}, { rootMargin: '150px' });
document.querySelectorAll('video[data-src]').forEach(v => seen.observe(v));
