# Soccer Freaks

[English](README.md) · [Español](README.es.md)

Um jogo de futebol de sete para um PlayStation 2 de verdade, escrito em C do zero: física moderna da bola, jogadores de
desenho animado e superpoderes que podem ser desligados. Roda a 60 quadros por segundo em 480i, 480p e 720p.

![Pontapé inicial](docs/match.png)

## O que tem

- **Uma bola que se comporta.** Resistência do ar, efeito, quiques, traves, rede de pano e contato com o corpo inteiro.
- **Partidas** contra a CPU em cinco níveis ou contra outra pessoa, com faltas, cartões, lesões, substituições, três
  formações, escanteios, faltas diretas e pênaltis.
- **Copa de 16 seleções**, das oitavas à final, com troféu.
- **Poderes freak**: chute de fogo, bola fantasma, teletransporte e muro de gelo. Dá para desligar nas opções.
- **Transmissão**: abertura, escalações, replays, reações da torcida e 17 comemorações com galeria.
- **32 troféus**, cinco bolas extras e dois times secretos, salvos no memory card.
- **Português, inglês e espanhol.**
- **Mods**: troque jogadores, rostos, uniformes, bandeiras, bola, estádios e taça sem compilar.
  Veja [docs/MODS.md](docs/MODS.md) (em inglês).

## Controles

| Botão | Com a bola | Sem a bola |
|---|---|---|
| Analógico esquerdo | Mover e mirar | Mover |
| Xis | Passe | Pressionar |
| Triângulo | Passe em profundidade | Saída do goleiro |
| Quadrado | Cruzamento | Carrinho |
| Círculo | Chute | Desarme |
| R2 | Correr | Correr |
| R1 | com círculo, chute colocado | Pressão em equipe |
| L1 | com círculo, cavadinha | Trocar de jogador |
| L1 + R1 | com círculo, chute forte | |
| L2 | Proteger; com círculo, chute de três dedos | |
| Analógico direito | Dribles | |
| Select / R3 | Escolher o poder / usar | Muro de gelo, ou parar um poder rival quando o anel fecha |
| Direcional | Cima e baixo: atacar ou segurar. Lados: formação | Igual |

## Compilar

É preciso ter [ps2dev](https://github.com/ps2dev/ps2dev), `mkisofs` e o
[Freak Engine](https://github.com/danielnuld/freak-engine) em uma pasta ao lado desta:

```sh
git clone https://github.com/danielnuld/freak-engine
git clone https://github.com/danielnuld/soccer-freaks
cd soccer-freaks
make iso
```

A imagem do disco fica em `out/`. Funciona em qualquer loader que aceite ISO e no PCSX2.

## Autor

Daniel Noé. Vídeos deste e de outros projetos de PS2 em [youtube.com/@danielnuld](https://www.youtube.com/@danielnuld).

## Aviso legal

Projeto gratuito de fã. Não é vendido e não é afiliado nem endossado por Sony, FIFA ou qualquer federação, clube ou
jogador. "PlayStation" e "PS2" são marcas da Sony Interactive Entertainment. Os nomes dos jogadores servem só para
identificá-los, a aparência é uma caricatura e os números são a opinião do autor. Se você é um deles ou o representa e
quer retirar um nome, abra uma issue e ele será retirado.

O código está sob a [licença MIT](LICENSE). Fontes, movimentos e vídeos de referência têm seus próprios autores:
[CREDITS.md](CREDITS.md).
