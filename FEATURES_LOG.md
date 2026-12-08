# Log de funcionalidades pedidas pelo Linus

## Regra

Nenhuma funcionalidade listada neste log pode ser modificada ou removida, a menos que o usuário (Linus) peça expressamente para modificá-la ou retirá-la.

Toda nova funcionalidade expressamente pedida por ele deve ser adicionada a este log no mesmo pull request. O mesmo vale quando ele pede expressamente para alterar ou retirar uma funcionalidade já listada: o log é atualizado nesse mesmo pull request. A entrada antiga permanece no histórico, marcada como substituída, e passa a valer o pedido novo.

Pedido expresso é o que o Linus escreveu: uma funcionalidade, uma mudança de comportamento ou uma remoção. Aceitar um pull request, deixar um agente decidir um detalhe, ou corrigir um defeito de compilação não autoriza mudar o que está descrito aqui.

Corrigir um defeito que impede uma funcionalidade listada de funcionar como este log descreve não é modificação da funcionalidade. Mudar o comportamento descrito é modificação e exige pedido expresso.

## Como ler

Cada seção abaixo é um pedido expresso do Linus, com a data, as palavras dele e onde a funcionalidade vive. O estado de cada item é **em vigor** ou **substituído**. [`FEATURES_MAP.md`](FEATURES_MAP.md) lista só o que continua em vigor.

<a id="v010-plugin"></a>
## 0.1.0 — plugin LOP (em vigor)

Pedido (2026-12-08): "I want to create plugin for OpenCPN that creates a function called LOP (line of position) to plot own ship position manually [...] It would have the same brand deck of my other plugin rullercompass and use what we learned making this plugin."

Plugin `lop_pi` (API 1.18) para Windows Win32, Ubuntu, Flatpak e Android arm64, com CI, releases e catálogo próprios como o NavTools. O botão da barra é o ícone padrão "Line of Position" (LOP) da IMO MSC.1/Circ.1609 (anexo, p. 19): círculo com as letras **LOP** e uma seta subindo para a direita, em formas cheias, chapa `#282828` e desenho `#B4B4B4` (rollover `#FFFFFF`, toggled `#898989`/`#FFFFFF`), seguro no nanosvg. Pedido (2026-12-08, teste do 001): "you didn't check on the standard if there is a standar Icon for this. there is." O botão fica marcado enquanto o painel LOP está aberto. Pedido (2026-12-08): "it does not show the LOP icon on the bar selected when I have the LOP dialog open".

<a id="v010-estimada"></a>
## 0.1.0 — navegação estimada (em vigor)

Pedido (2026-12-08): "It would change the own ship position based on the last plotted position and estimate based on the current speed and drift (calculated by last position records or by manual input of STW, and manual or automatic input of HDG)."

A estimada parte de um ponto: a posição do GPS, um ponto tocado na carta ou latitude e longitude digitadas. A cada segundo a posição avança pelo vetor fundo = vetor superfície (proa, velocidade na superfície) + vetor corrente (rumo e velocidade da corrente), Miguens Vol. I pp. 155–159, em navegação loxodrômica (Mercator). Proa da agulha quando marcada e recebida há no máximo 5 s; senão, a digitada. Cada valor novo começa uma pernada nova a partir da posição do momento. Um valor digitado vale ao tocar Enter (✓ no teclado do Android), ao sair do campo ou ao fechar o teclado, não a cada tecla: no teste do 001, "270" passava por "2" e o navio pulava. Tocar num campo seleciona o texto, para o que se digita substituir o valor. Valor inválido fica marcado e vale o último válido. Os campos Lat e Lon mostram o ponto de partida da estimada a cada partida nova. Corrente calculada a partir de posições observadas fica para o ciclo 002.

<a id="v010-sobrepor"></a>
## 0.1.0 — Sobrepor GPS (em vigor)

Pedido (2026-12-08): "it will use the real GPS position as a default, but this plugin can override GPS position if this checked this option."

O GPS real é o padrão; **Sobrepor GPS** sempre começa desmarcado. Marcado, o plugin envia RMC e GGA a 1 Hz pelo `PushNMEABuffer` e põe a fonte `virtual:0;GPRMC` (e `GPGGA`) no topo dos mapas de prioridade de posição e velocidade do OpenCPN (`UpdateAndApplyPriorityMaps`, procurada em tempo de execução). Os mapas do dono são gravados antes, na configuração do plugin, e voltam ao desmarcar, ao descarregar o plugin e, depois de uma queda, na partida seguinte. Sem essa função no OpenCPN, ou sem nenhuma posição, a caixa fica desabilitada com uma dica. A posição enviada vai marcada como estimada (RMC modo `E`, GGA qualidade 6) ou, quando é um ponto posto à mão e parado, manual (`M`, 7).

<a id="v010-borda"></a>
## 0.1.0 — borda amarela (em vigor)

Pedido (2026-12-08): "if the position is overridden by this plugin, it should be obvious to the user" (exemplo do dono: bordas amarelas na tela), no desktop e no Android, sumindo assim que a opção é desmarcada.

Enquanto **Sobrepor GPS** está marcado, cada carta tem uma moldura amarela nos quatro lados (6 DIP no desktop, 1,5 mm no Android) e o rótulo **GPS SOBREPOSTO - ESTIMADA** (ou **- MANUAL**) no alto, no caminho DC, OpenGL e OpenGL ES. Amarelo de dia, amarelo mais escuro no crepúsculo e à noite. Desmarcar redesenha as cartas sem a moldura.

<a id="v010-cliques"></a>
## 0.1.0 — poucos cliques (em vigor)

Pedido (2026-12-08): "It has to be user-friendly, with few clicks to get the position."

Partir do GPS: botão da barra, digitar a velocidade, marcar **Sobrepor GPS** (3 ações; sem ponto de partida, a estimada parte do GPS). Ponto na carta: botão da barra, **Marcar aqui**, tocar na carta, marcar **Sobrepor GPS** (4 ações). Controles de toque com pelo menos 7 mm no Android; botões e campos de um mesmo grupo com o mesmo tamanho.
