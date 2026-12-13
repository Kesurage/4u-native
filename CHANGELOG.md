# Changelog

[Español más abajo](#español)

## 2.6.1

The 1080p round - your phone's own switch from 720 to 1080 (the default) more than doubled the app's drawing cost, and the GPU carried it only half the time: the average was 47.9 FPS, but one frame in a hundred took 36 ms and more - the "15 FPS" spikes. This round gives that cost back to you, as a row:

- **App picture size ([Graphics] → Picture and sound, right under the 3D resolution): Native / 720p / 540p.** The app draws its whole own picture - the game screens, the HUD, the touch controls - into a picture of at most that height (the width follows your window's own shape), and the phone scales it up to its own screen: smooth, nothing cropped, nothing barred, nothing stretched, every control exactly where your finger expects it. Your phone's own screen resolution is not touched - a 1080p phone stays 1080p. On your 2460x1080 phone, 720p means the app draws at 1640x720 (a 1.5x scale) instead of 2460x1080 - the composite costs what it did when the phone itself was 720.
- **The 3D resolution follows it.** The 3D resolution row reads the capped size too, so 100% on a 1080p phone capped at 720p draws the game at the same 3x of the 3DS's 400x240 (1200x720) it always drew at 720 - one row owns the whole cost, not two rows to tune against each other.
- **Why this and not the phone's own setting:** turning the phone back to 720 would shrink EVERYTHING (the HUD, the menus, the text) to 720's blur; the row keeps the phone at its sharp 1080 default and only the app's own picture is drawn lighter. If you prefer the phone at 720, both work - the row never fights the device.
- The "consistent 60" honest note: the spikes were the GPU's cost crossing the frame budget, and this row moves that cost down 2-3x on your phone. What it cannot do is make the phone's thermal governor never slow the CPU after a long hunt - at 33°C yours was still at full speed, so with this row the 60 should hold. Native: exactly the behaviour of 2.6.0 and before.

## 2.6.0

The performance round - every change here answers "better fps and better performance", and the first one is a fix of my own:

- **The 18-20 FPS round, found and fixed.** Three causes, two of them mine: (1) 2.5.0 re-armed your saved FrameGen=on at a 60 FPS limit - frame generation DOUBLES the GPU's draw work to show 120, and a Helio G99's Mali-G57 does not have that. Frame generation now refuses a limit over 40, honestly and up front: it is for 30 (or 40) on a 60/120 Hz screen, nothing else, and the row's help says so. With your 60 limit it stays out of the way entirely. (2) The 2.5.0 display-rate flip fired on EVERY frame-generation state change - every menu opened, every skip - and each one re-picked the display mode, which is a hitch of its own on these panels. The panel now moves only when a pause or a resume lasts (15 s held, never more than once a 15 s window). (3) The 2.5.0 glow widening read 50 texture taps per pixel in the one colour pass - the glow layer is gone entirely (see the bloom fix below), and those taps went with it.
- **FXAA and Game clarity: removed, at your word.** Both were real code that ran - but their look never convinced, and clarity's history (a gate that kept it dead at honest settings until 2.5.0) earned the distrust. The rows, the shaders, the passes and the settings keys are gone; a saved ini's Fxaa/Clarity keys read as off and break nothing.
- **Bloom leaking: the real fix - the source is gone.** The leak was the app's OWN glow layer: it ran on the whole picture with no way to know where the HUD is, so the white HUD text (numbers, timer, quest text) glowed like the fires. The game's Bloom row now drives the ENGINE's own bloom alone - as on a real 3DS, with the engine's own HUD masks. No app-side glow exists to leak, and the 50 taps it cost went with it.
- **Damage number size under the MH4U system style: the row is gone, honestly.** The size ladder was real code there, but under mh4sd every number's size is the hit's own damage first (the 0.9-1.9 scale, this port's reading of the game's booking) - the ladder's steps vanished inside that spread and read as "locked". The size row now shows only for the styles whose size IS the row's (Classic, Outlined, Compact, Burst); under mh4sd the damage sizes the numbers, and the style's help says exactly that.
- **"A better fsr system, extend it to fsr2" - researched, answered honestly, and improved where it can be.** FSR 2 (and every temporal upscaler: DLSS, XeSS, SGSR 2, Arm ASR) is not a better filter - it is a different contract: per-pixel motion vectors, the depth buffer and camera jitter from the game's OWN renderer, accumulated over history frames (AMD's own integration manual says all of it). The 3DS hands this app exactly one colour picture per screen - no depth ever crosses that bridge, and the engine will never emit motion vectors - so a "port" here would be a fake that guesses motion from colour and smears. What CAN be improved is the cost of what runs: at sharpness 0 the RCAS pass is skipped entirely (a full-screen pass saved), and the sharpness row serves both FSR 1 and SGSR 1. The honest verdict sits in the sharpness row's own help.

## 2.5.0

The merge round: upstream khorne-hub's 1.1 merged in full (62 files: named control profiles and per-button pictures, the auto-run button, ZR chat in towns, the vignette, the heat limit for fanned phones, the FPS counter's size, 3D resolution to 200%, 30 FPS pacing on Android 12+, the Adreno 610 fix narrowed to its old drivers, save backups, the chat window by either corner, the Smithy's What's ahead, invite from chat, the online-mods notice), and on top of it:

- **FSR 1 is back, and this time it runs.** Restored on upstream's own v11 machinery (their mode-driven fsr1_set), with the sharpness row beside it. The Upscale row: Smooth, Sharp pixels, FSR 1, SGSR 1 - and both scalers now live in one place (fsr1.cpp), so the SGSR row does not feed a second, separate chain any more.
- **Frame generation is back**, upstream's engine restored whole (the made-picture block, the vsync cadence, the pauses). It was merged, not resurrected - upstream's 1.0.2.7/1.1 carries the smear fixes for it.
- **Game clarity: the truth found - it never ran.** The filtered draw path (the only program that carries the clarity shader) opened only when a colour row was non-neutral or the glow was on. At the honest settings - colour rows at their defaults, glow off - the path never ran: three rounds tuned a shader that never executed, and "it's useless" was the literal truth. Fixed twice over: the gate now counts clarity as its own reason to draw, and moving the clarity row re-opens the path on the spot. The bounce ring is widened to 5x5 too - the depthless half of RTGI's look (a real radiance smear, warm-shifted), honestly named in the row's help.
- **FXAA: alive on every path** - including Smooth with a scale (it runs on the picture before the plain draw scales it).
- **Bloom leaking: two leaks, two fixes.** A duplicate Bloom row had leaked into the Upscale page (one row now, on Screen filters where it belongs), and the app's own glow had no hold-out - so the white HUD text (numbers, timer, quest text) glowed like the fires do. The glow now holds out flat bright fields (what HUD ink IS) using the taps it already reads: no new cost, letters stop glowing, lights keep theirs.
- **The huge FPS drops: found on your own log.** FrameGen was on at 60 on the Helio G99's Mali-G57 - and when frame generation pauses itself (a weak GPU falling behind), the screen STAYED at twice the FPS limit, the pacer waiting on a 120 Hz grid nothing was filling. The verdict now reaches the display: each pause drops the panel to the limit's rate, each resume back to 2x. (The ini is not the lag: settings are cached in memory, nothing re-reads a file per frame.)
- **Ray tracing / RTGI: asked for, answered honestly.** The renderer's contract hands the app side exactly one thing per screen: the colour picture (RGBA8). No depth buffer crosses the bridge - present.h's SharedPicture has no depth aspect, and RTShade's RTGI core (like every ReShade GI/AO shader) reads depth first. A no-depth "port" would be a luma-guess fake - the exact artifact class RTShade's README guards against. What its look does without depth (the warm-light/cool-shade bounce, now on a 5x5 ring) is in Game clarity, and the day a renderer build exports depth the way it exports colour, the real pass slots into the same chain.

## 2.4.0

The "focus on what currently is available and can be better" round: the rows that promised and never delivered are gone, and the two that stayed were made to work.

- **FSR 1: removed.** Its two passes (EASU + RCAS) never drew one pixel at your settings - the same dead-chain gate that silenced the depth of field and FXAA - so the row promised what never ran. The Upscale filter row is now: Smooth, SGSR 1, Sharp bilinear. A saved "fsr1" reads as Smooth.
- **Frame generation: removed whole** - the app's own (the made-picture engine) and the add-in slot (liblsfg.so), rows and all. The game's pictures are shown as they come; the FPS limiter and the refresh-rate picker stay.
- **Ray tracing: the row that refused is gone too**, at your own rule - "if ray tracing is not possible don't do it". The reason it refused (the renderer hands no depth buffer to the picture side) is still true, and it is now said in the Game clarity help instead of on a row of its own.
- **Colour grade HD: removed** ("barely changes anything" - a 0.42 luma S-curve is a whisper by design; the whisper read as nothing). The depth people want from a grade is in Game clarity now.
- **Game clarity: rebuilt on RTShade's look** (the free ray-tracing ReShade presets you sent - github.com/DHYCIX/RTShade). Honest words: RTShade's core - RTGI bounce light and AO contact shadows - reads the game's depth buffer, which this renderer never exposes, so no ray tracing is claimed here. What its look does WITHOUT depth, in the colour pass the screen already runs: bounce light (lights warmed, shadows cooled), crease depth (a wide two-ring unsharp - the 2.3.0 one-tap ring at the picture's own 240p was erased by the upscale, so "doesn't do shit" was the literal truth), and vibrance. It sticks, and it is visible.
- **THE DAMAGE NUMBERS BUG, found and fixed**: the size, colour and style rows all said "applies at once" - but they only wrote the menu's draft, the numbers read the settings file (every half second), and the file was written only at Save. So changing the size changed nothing mid-menu - "locked", exactly as you said - and closing without Save lost it. All three rows now write their key at the moment you change it. (The damage-driven size scale itself works: 0.9x for a poke, 1.9x for a Wyvern's Fire, and the pop/crit/marks animations all play - they were only ever invisible behind the row that never applied.)

## 2.3.0

The round your reports asked for: the rows that did nothing are gone or fixed, and the ones that stayed were made to actually work - the code agreed with every report.

- **The picture chain's rows were dead, and now they run.** Everything the 2.2.0 round added (the depth of field, the pixel-art upscale filters, FXAA) hung behind a gate that only opened with the FSR 1 upscaler on - and the FSR 1 row is not the default, so at your settings none of it ever drew a single pass. That is why the depth of field "did nothing" and FXAA "didn't work". The gate is fixed: FXAA now runs at any upscale setting, at the picture's own size when no scaler runs.
- **Depth of field: removed, at your word** - the engine's own Depth of field row (the game's real one, drawn from the game's depth) stays.
- **The other upscale filters: removed** (Nearest, Catmull-Rom, MMPX, xBRZ, Anime4K) - they were doubly dead: choosing one switched the upscaler path off under it, so no one ever saw one run. What stays: Smooth, FSR 1, SGSR 1 and Sharp bilinear (the pixel-break fix). A saved setting holding a removed filter reads as Smooth.
- **FXAA had a colour bug besides**: its flat-area shortcut would have returned grey pixels for most of the picture had it ever run. Fixed with the gate.
- **Game clarity, made the look you described** - "similar to HDR, more vibrant and realistic, waters clearer": vibrance (the colours pushed hardest where they are weakest, no plastic skin, no clipping) plus a visible local contrast on edges and textures. And it STAYS now: the row was never applied at the app's start - every start began with it off, your "it doesn't stick". Both fixed.
- **The frame generation add-in, made real.** The honest answer to "I can't add the dll": a Windows .dll cannot load on Android - the file must be an ARM64 liblsfg.so (a build of an open-source frame-generation project wired to the four C calls in lsfg.h). And the slot could never find any file anyway: it searched a place nothing ever set, and a library that loaded was never once called. Now: drop liblsfg.so in the game's USER folder (the one with your saves and mh4u.ini), the app copies it to its own storage, and with Frame generation on and x2 the library draws the made frame. x3/x4 are refused in the row's own words until the present loop can truly show two made frames between a pair - no fake numbers.
- **Performance**: the removed filters are four passes and five shader programs the picture will never pay for again; the chain's programs are compiled only when their row is on; clarity rides the colour pass the screen already runs.

## 2.2.1

This one fixes the way the app reaches your phone - found in a player's own log, which showed a phone still on 2.1.1 after "updating" twice in one day.

- **One Latest release, finally.** Every release of this fork was published as a pre-release, so GitHub's releases page showed a wall of identically-named builds with no "Latest" badge among them, and the address that asks for the newest (`/releases/latest`) answered nothing at all. The newest build is now the page's single, marked Latest release, its APK named with the version (`MH4U-2.2.1.apk`): what you tap is what you get, and no two releases share a file name in your phone's Downloads.
- **The in-app update check looks at the right repository now.** It asked the original author's repository - where this fork's versions never appear - and its "new version" notice pointed there too. Both now point at this fork's own Latest release, and a check that compares versions can finally see one.
- **The signing check tells the truth about this build.** The "not the official version" notice compared your APK's signature against the original author's key, so every build of this fork called itself unofficial and sent you to install from elsewhere - the very trap that kept a phone on 2.1.1. It now checks this build's own key, and the About page's download link goes to this fork's releases (the author's credit stays where it belongs).

## 2.2.0

The ReShade layer is gone entirely, at your word, replaced by the app's own picture chain - no shader format to translate, no imports, no marketplace: everything is a first-class setting now.

- **The picture chain (new)**: our own depth of field (half-size separable blur, the hunting HUD never blurred, a strength and a focus row), FXAA (one pass after the scaler), and the game clarity (local contrast in the colour pass - it costs almost nothing). The engine's own Bloom, Motion blur, DoF, Radial blur and Haze stay beside them, as they were.
- **The filters (the set you asked for)**: the Upscale filter row grew **Sharp bilinear** (the blend snapped to the texel grid), **Nearest**, **Catmull-Rom**, **MMPX**, **xBRZ** and **Anime4K** - our own implementations of those public algorithms, beside FSR 1 and SGSR 1. FSR 1 keeps its sharpness row.
- **The pixel break at a lower 3D resolution, fixed**: the picture is now drawn into a buffer snapped to whole multiples of the game's own size before it is scaled to the window - the one-pixel wobble and shimmer at 50-80% scale are gone (and Sharp bilinear holds the grid too).
- **Frame generation grew the add-in slot**: the built-in one stays (Simple, x2); beside it, a **documented C ABI** (four calls, in the app's lsfg.h) lets a build of an open-source frame-generation library (liblsfg.so in the user folder) draw x2/x3/x4 - with the honest words on the row: no library, nothing changes; a library that does not speak the ABI is refused in its own words.
- **HDR is gone** (the PC-side rows and keys), as you asked - useless on this app's window.
- **Ray tracing: refused honestly, not faked.** It needs the game's depth buffer, and the renderer this app is built on does not hand the depth to the picture side - a screen-space reflection would be built on a depth it cannot read. The row says exactly that, and points at what IS real: the engine's own lighting, the app's own DoF, the clarity.
- **Better for Mali**: the DoF blurs at half size, the clarity rides a pass that already runs, the kernels are one pass each - and off is zero draws, always.

## 2.6.2

The 2.6.1 was wrong, twice, and this round fixes it properly - the honest answer to "the game looks weird and uneven, still lags even at 720p":

- **2.6.1's first flaw: the picture was garbled.** It capped the app's drawing by a renderer scale, which also multiplied the draws the app makes into its own internal pictures (the upright copies your phone's path uses) - those draws work in the picture's own pixel units, so at the extra scale they overran and clipped. That was the "weird and uneven" picture. The render scale is gone, every line of it.
- **2.6.1's second flaw: it saved nothing.** A renderer scale never changed the window's own buffer - the phone still rasterized the whole 1080p frame, so "720p" cost exactly what native did. That was the "still lags even at 720p".
- **The real fix is the one you named: the app now adapts to Android itself.** App picture size (the same row, same place) now makes the app's own drawing SURFACE 720p - the Android way, the surface created at that size before the app ever starts drawing, and the phone's compositor scales it up to the panel (smooth, no crop, no bars, no stretch, nothing touched on your phone's own 1080p setting). This time the saving is real: the app's whole frame - the game screens, the HUD, the touch controls - is composed at 1640x720 instead of 2460x1080, 2.25x cheaper, exactly what it drew when the phone itself was 720.
- **One honest change of shape: the row takes effect at the next start of the app.** The surface is made once, before the game starts - changing it under a running game would tear the whole picture away. Pick 720p, close and open the app: the log's first lines will say `window scale: the app's surface 1640x720, the panel 2460x1080`.
- **Frame generation (the "Frame smoothing" row) is allowed at a 60 FPS limit when this row is on.** The old refusal was honest - at 60 the made pictures cost more GPU than they were worth - but with the surface at 720p the composite is 2.25x cheaper and the made pictures are worth their cost again: the row's help says as much. With it on and a 60 limit, 60 stays what you see even when the game dips below.

## Espanol (2.6.2)

La 2.6.1 estaba mal, dos veces, y esta ronda lo arregla de verdad - la respuesta honesta a "el juego se ve raro y desparejo, sigue con lag incluso a 720p":

- **El primer defecto de la 2.6.1: la imagen destrozada.** Limitaba el dibujo con una escala del renderer, que tambien multiplicaba los dibujos que la app hace hacia sus propias imagenes internas (las copias verticales que usa el camino de tu telefono) - esos dibujos van en los pixeles propios de la imagen, y con la escala extra se pasaban y se recortaban. Eso era lo "raro y desparejo". La escala del renderer se fue, toda.
- **El segundo defecto de la 2.6.1: no ahorraba nada.** Una escala del renderer nunca cambio el buffer propio de la ventana - el telefono seguia rasterizando el cuadro entero a 1080p, asi que "720p" costaba exactamente lo mismo que nativo. Eso era el "sigue con lag incluso a 720p".
- **La solucion de verdad es la que vos nombraste: la app ahora se adapta al propio Android.** Tamano de la imagen de la app (la misma fila, el mismo lugar) ahora hace que la propia SUPERFICIE de dibujo de la app sea 720p - a la manera de Android, la superficie creada a ese tamano antes de que la app empiece a dibujar, y el compositor del telefono la agranda hasta el panel (suave, sin recortes, sin barras, sin estirar, sin tocar tu propio ajuste 1080p del telefono). Esta vez el ahorro es real: el cuadro entero de la app - las pantallas del juego, el HUD, los controles - se compone a 1640x720 en vez de 2460x1080, 2.25 veces mas barato, exactamente lo que dibujaba cuando el telefono mismo era 720.
- **Un cambio honesto de forma: la fila se aplica al VOLVER A ABRIR la app.** La superficie se crea una vez, antes de que el juego arranque - cambiarla con el juego corriendo romperia toda la imagen. Elegis 720p, cerras y abris la app: las primeras lineas del log diran `window scale: the app's surface 1640x720, the panel 2460x1080`.
- **La generacion de cuadros (la fila de "suavizado de cuadros") se permite con un limite de 60 FPS cuando esta fila esta puesta.** La vieja negacion era honesta - a 60 las imagenes hechas costaban mas GPU de lo que valian - pero con la superficie a 720p el compuesto cuesta 2.25 veces menos y las imagenes hechas vuelven a valer su costo: la ayuda de la fila lo dice. Con ella puesta y un limite de 60, el 60 sigue siendo lo que ves incluso cuando el juego cae un poco.

## Espanol (2.6.1)

La ronda del 1080p - el cambio del propio telefono de 720 a 1080 (el valor de fabrica) duplico con creces el costo de dibujo de la app, y la GPU lo sostuvo solo la mitad del tiempo: el promedio era 47.9 FPS, pero un cuadro de cada cien tardaba 36 ms o mas - los picos de "15 FPS". Esta ronda te devuelve ese costo, como una fila:

- **Tamano de la imagen de la app ([Gráficos] → Imagen y sonido, justo bajo la resolucion 3D): Nativa / 720p / 540p.** La app dibuja su imagen entera - las pantallas del juego, el HUD, los controles tactiles - en una imagen de esa altura como mucho (el ancho sigue la forma propia de tu ventana), y el telefono la agranda hasta su propia pantalla: suave, sin recortes, sin barras, sin estirar, cada control exactamente donde tu dedo lo espera. La resolucion propia de tu telefono no se toca - un telefono 1080p sigue en 1080p. En tu telefono de 2460x1080, 720p significa que la app dibuja a 1640x720 (una escala de 1.5x) en vez de 2460x1080 - el compuesto cuesta lo que costaba cuando el telefono mismo era 720.
- **La resolucion 3D lo sigue.** La fila de resolucion 3D tambien lee el tamano con tope, asi que 100% en un telefono 1080p con tope de 720p dibuja el juego a los mismos 3x de los 400x240 de la 3DS (1200x720) que siempre dibujo a 720 - una fila es duena de todo el costo, no dos filas que pelearse entre si.
- **Por que esto y no el ajuste del telefono:** volver el telefono a 720 encogeria TODO (el HUD, los menus, el texto) al desenfoque de 720; la fila deja el telefono en su 1080 nítido de fabrica y solo la imagen propia de la app se dibuja mas liviana. Si prefieres el telefono en 720, ambos sirven - la fila nunca pelea con el aparato.
- La nota honesta del "60 consistente": los picos eran el costo de la GPU cruzando el presupuesto del cuadro, y esta fila baja ese costo 2-3 veces en tu telefono. Lo que no puede hacer es que el gobernador termico del telefono nunca frene el CPU tras una caceria larga - al 33% el tuyo seguia a toda velocidad, asi que con esta fila el 60 deberia sostenerse. Nativa: exactamente el comportamiento de 2.6.0 y antes.

## Espanol (2.6.0)

La ronda de rendimiento - cada cambio de esta versión responde a "mejores fps y mejor rendimiento", y el primero es un arreglo mío:

- **La ronda de 18-20 FPS, encontrada y arreglada.** Tres causas, dos mías: (1) 2.5.0 re-armó tu FrameGen=on guardado con un límite de 60 FPS - la generacion de cuadros DUPLICA el trabajo de dibujo de la GPU para mostrar 120, y el Mali-G57 de un Helio G99 no tiene eso. Ahora la generacion se rehúsa con un límite sobre 40, con honestidad y de entrada: es para 30 (o 40) en una pantalla de 60/120 Hz, nada más, y la ayuda de la fila lo dice. Con tu límite de 60 no se mete en el camino. (2) El cambio de tasa de 2.5.0 se disparaba en CADA cambio de estado de la generacion - cada menú abierto, cada salto - y cada uno re-eligía el modo de la pantalla, que es un tirón propio en estos paneles. El panel ahora solo se mueve cuando una pausa o una reanudación dura (15 s sostenidos, nunca más de una vez cada ventana de 15 s). (3) El ensanchado del brillo de 2.5.0 leía 50 muestras de textura por pixel en la única pasada de color - la capa de brillo se fue entera (ver el fix del bloom abajo), y esas muestras con ella.
- **FXAA y la Claridad del juego: removidos, a tu palabra.** Ambos eran código real que corría - pero su aspecto nunca convenció, y la historia de la claridad (una compuerta que la mantuvo muerta con ajustes honestos hasta 2.5.0) ganó la desconfianza. Las filas, los shaders, las pasadas y las llaves de ajustes se fueron; un Fxaa/Clarity guardado en el ini se lee como apagado y no rompe nada.
- **El bloom que se fuga: el fix real - la fuente se fue.** La fuga era la capa de brillo PROPIA de la app: corría sobre toda la imagen sin forma de saber dónde está el HUD, así que el texto blanco del HUD (números, reloj, texto de misión) brillaba como los fuegos. La fila de Bloom del juego ahora maneja SOLO el bloom del MOTOR - como en una 3DS real, con las máscaras propias del motor para el HUD. No existe un brillo del lado de la app que pueda fugarse, y las 50 muestras que costaba se fueron con él.
- **El tamaño de los números de daño bajo el estilo del sistema MH4U: la fila se fue, con honestidad.** La escalera de tamaños era código real ahí, pero bajo mh4sd el tamaño de cada número es primero el daño del propio golpe (la escala 0.9-1.9, la lectura propia de este puerto de lo que el juego anota) - los pasos de la escalera se perdían dentro de ese rango y se leían como "trabados". La fila de tamaño ahora se muestra solo para los estilos cuyo tamaño ES el de la fila (Clásico, Contorno, Compacto, Ráfaga); bajo mh4sd el daño da el tamaño, y la ayuda del estilo lo dice exactamente.
- **"Un mejor sistema fsr, extiéndelo a fsr2" - investigado, respondido con honestidad, y mejorado donde se puede.** FSR 2 (y todo escalador temporal: DLSS, XeSS, SGSR 2, Arm ASR) no es un mejor filtro - es otro contrato: vectores de movimiento por pixel, el buffer de profundidad y jitter de cámara desde el renderizador del PROPIO juego, acumulados sobre cuadros de historia (el manual de integración de AMD lo dice todo). La 3DS le entrega a esta app exactamente una imagen a color por pantalla - ninguna profundidad cruza ese puente, y el motor nunca va a emitir vectores de movimiento - así que un "port" aquí sería un falso que adivina el movimiento desde el color y emborrona. Lo que SÍ se puede mejorar es el costo de lo que corre: con nitidez 0 la pasada RCAS se salta entera (una pasada completa menos), y la fila de nitidez sirve a FSR 1 y SGSR 1 ambos. El veredicto honesto vive en la ayuda de la propia fila de nitidez.

## Espanol (2.5.0)

La ronda de la fusion: upstream khorne-hub 1.1 fusionado completo (62 archivos: perfiles de controles con nombre, imagenes por boton, el boton de correr solo, ZR abre el chat en los pueblos, la vineta, el limite de calor, el tamano del contador de FPS, la resolucion 3D al 200 %, el ritmo de 30 FPS en Android 12+, el fix del Adreno 610 acotado a sus viejos drivers, respaldos de partidas, la ventana de chat por cualquiera de las esquinas) y sobre eso:

- **FSR 1 esta de vuelta, y esta vez corre.** Restaurado sobre la maquinaria v11 del propio upstream (su fsr1_set por modos), con su fila de nitidez al lado. La fila de escalado: Suave, Pixeles nítidos, FSR 1, SGSR 1 - y ambos escaladores viven en un solo lugar (fsr1.cpp).
- **La generacion de cuadros esta de vuelta**, el motor de upstream restaurado entero (con sus fixes del smear del 1.0.2.7).
- **Claridad del juego: la verdad encontrada - nunca corrio.** El camino de dibujado filtrado (el unico programa que lleva el shader de claridad) se abria solo con una fila de color no neutral o el brillo prendido. Con los ajustes honestos - color por defecto, brillo apagado - nunca corrio: tres rondas afinaron un shader que nunca se ejecuto. Arreglado dos veces: la compuerta cuenta la claridad como razon propia, y mover la fila re-abre el camino al instante. El anillo de rebote ahora es 5x5 - la mitad sin profundidad del aspecto RTGI (un manchado real de radiacion, calentado), dicho con honestidad en la ayuda.
- **FXAA: vivo en todos los caminos** - incluso Suave con escala (corre sobre la imagen antes de que el dibujado simple la agrande).
- **El bloom que se fugaba: dos fugas, dos arreglos.** Una fila de Bloom duplicada se habia fugado a la pagina de Escalado (una fila ahora, en Filtros de pantalla donde pertenece), y el brillo propio de la app no tenia exclusion - el texto blanco del HUD (numeros, reloj, texto de mision) brillaba como los fuegos. El brillo ahora excluye los campos claros planos (lo que la tinta del HUD ES) con las mismas muestras que ya leia: sin costo nuevo, las letras dejan de brillar, las luces conservan el suyo.
- **Las caidas enormes de FPS: encontradas en tu propio log.** FrameGen estaba prendido a 60 en el Mali-G57 del Helio G99 - y cuando la generacion se pausa sola (una GPU debil quedandose atras), la pantalla SE QUEDABA al doble del limite, el ritmo esperando una reticula de 120 Hz que nada llenaba. El veredicto ahora llega a la pantalla: cada pausa baja el panel a la tasa del limite, cada reanudacion vuelve a 2x. (El ini no es la causa: los ajustes estan cacheados en memoria, nada re-lee un archivo por cuadro.)
- **Ray tracing / RTGI: pedido, respondido con honestidad.** El contrato del renderizador entrega al lado de la app exactamente una cosa por pantalla: la imagen a color (RGBA8). Ningun buffer de profundidad cruza el puente - el SharedPicture de present.h no tiene aspecto de profundidad, y el nucleo RTGI de RTShade (como todo shader GI/AO de ReShade) lee la profundidad primero. Un "port" sin profundidad seria un falso adivinado por luma. Lo que su aspecto hace sin profundidad (el rebote calido/frio, ahora en anillo 5x5) esta en la Claridad del juego, y el dia que una build del renderizador exporte la profundidad como exporta el color, la pasada real entra en la misma cadena.

## Espanol (2.4.0)

La ronda de "enfoquemonos en lo que ya esta disponible y puede mejorar": las filas que prometian y nunca cumplieron se fueron, y las dos que se quedaron fueron hechas funcionar.

- **FSR 1: quitado.** Sus dos pasadas (EASU + RCAS) nunca dibujaron un pixel con tus ajustes - la misma compuerta de la cadena muerta que silencio el desenfoque y el FXAA - asi que la fila prometia lo que nunca corrio. La fila de filtro de escalado ahora es: Suave, SGSR 1, Bilineal nitido. Un "fsr1" guardado se lee como Suave.
- **Generacion de cuadros: quitada entera** - la propia de la app (el motor de cuadros hechos) y el slot del complemento (liblsfg.so), filas y todo. Las imagenes del juego se muestran como vienen; el limitador de FPS y el selector de tasa de refresco se quedan.
- **Ray tracing: la fila que se negaba tambien se fue**, por tu propia regla - "si el ray tracing no es posible, no lo hagas". La razon de su negativa (el renderizador no entrega el buffer de profundidad al lado de la imagen) sigue siendo verdad, y ahora se dice en la ayuda de la Claridad del juego en vez de en una fila propia.
- **Etalonaje HD: quitado** ("apenas cambia algo" - una curva S de 0.42 en la luma es un susurro a proposito; el susurro se leyo como nada). La profundidad que se quiere de un etalonaje esta en la Claridad del juego ahora.
- **Claridad del juego: reconstruida sobre el aspecto de RTShade** (los presets gratis de ray tracing para ReShade que enviaste - github.com/DHYCIX/RTShade). Palabras honestas: el nucleo de RTShade - la luz rebotada RTGI y las sombras de contacto AO - lee el buffer de profundidad del juego, que este renderizador nunca expone, asi que aqui no se promete ray tracing. Lo que su aspecto hace SIN profundidad, en la pasada de color que la pantalla ya corre: luz rebotada (las luces calientes, las sombras frias), profundidad de pliegues (un enfoque ancho de dos anillos - el anillo de un texel de 2.3.0 al 240p propio de la imagen lo borraba el escalado, asi que el "no hace nada" era la verdad literal) y vibracion. Se queda, y se ve.
- **EL BUG DE LOS NUMEROS DE DANO, encontrado y arreglado**: las filas de tamano, color y estilo decian "se aplica al momento" - pero solo escribian el borrador del menu, los numeros leen el archivo de ajustes (cada medio segundo), y el archivo solo se escribia al Guardar. Cambiar el tamano no cambiaba nada en el menu - "bloqueado", tal como dijiste - y cerrar sin Guardar lo perdia. Las tres filas escriben su clave en el momento de cambiarla. (La escala por dano en si funciona: 0.9x para un golpe leve, 1.9x para un Fuego de Wyvern, y las animaciones de salto/critico/marcas se reproducen - solo eran invisibles detras de la fila que nunca se aplicaba.)

## Espanol (2.3.0)

La ronda que pidieron tus reportes: las filas que no hacian nada se quitaron o se arreglaron, y las que se quedaron fueron hechas para funcionar de verdad - el codigo estaba de acuerdo con cada reporte.

- **Las filas de la cadena de imagen estaban muertas, y ahora corren.** Todo lo que agrego la ronda 2.2.0 (el desenfoque de profundidad, los filtros pixel-art de escalado, FXAA) colgaba de una compuerta que solo se abria con el escalador FSR 1 activado - y la fila FSR 1 no es la que viene de fabrica, asi que con tus ajustes nada de eso dibujo una sola pasada. Por eso el desenfoque "no hacia nada" y el FXAA "no funcionaba". La compuerta esta arreglada: FXAA corre con cualquier filtro de escalado, al tamano propio de la imagen cuando no hay escalador.
- **Desenfoque de profundidad: quitado, a tu palabra** - la fila de Profundidad de campo del motor (la real, dibujada desde la profundidad del juego) se queda.
- **Los otros filtros de escalado: quitados** (Vecino mas cercano, Catmull-Rom, MMPX, xBRZ, Anime4K) - estaban doblemente muertos: elegir uno apagaba el camino del escalador debajo, asi que nadie vio correr uno nunca. Quedan: Suave, FSR 1, SGSR 1 y Bilineal nitido (la solucion del pixel roto). Un ajuste guardado con un filtro quitado se lee como Suave.
- **FXAA tenia ademas un fallo de color**: su atajo de zonas planas habria devuelto pixeles grises en casi toda la imagen, de haber corrido. Arreglado con la compuerta.
- **Claridad del juego, hecha el aspecto que describiste** - "similar a HDR, mas vibrante y realista, las aguas mas claras": vibracion (los colores empujados mas donde mas flojos, sin pieles plasticas, sin saturar) mas un contraste local visible en bordes y texturas. Y ahora SE QUEDA: la fila nunca se aplicaba al arrancar la app - cada arranque empezaba con ella apagada, tu "no se guarda". Ambos arreglados.
- **El complemento de generacion de cuadros, hecho real.** La respuesta honesta a "no puedo agregar la dll": una .dll de Windows no puede cargarse en Android - el archivo debe ser un liblsfg.so ARM64 (una build de un proyecto abierto de generacion conectada a las cuatro llamadas C del lsfg.h). Y el slot nunca pudo encontrar archivo alguno: buscaba en un lugar que nada fijaba, y una biblioteca cargada nunca fue llamada. Ahora: pon liblsfg.so en la carpeta de USUARIO del juego (la de tus partidas y el mh4u.ini), la app la copia a su almacenamiento, y con la generacion activada y x2 la biblioteca dibuja el cuadro hecho. x3/x4 se rechazan con las palabras de la fila hasta que el bucle pueda mostrar de verdad dos cuadros hechos entre un par - sin numeros falsos.
- **Rendimiento**: los filtros quitados son cuatro pasadas y cinco programas de sombreado que la imagen nunca volvera a pagar; los programas de la cadena se compilan solo cuando su fila esta activada; la claridad va en la pasada de color que la pantalla ya corre.

## Espanol (2.2.1)

Esta corrige el camino de la app a tu telefono - encontrado en el log de un jugador, que mostraba un telefono aun en 2.1.1 despues de "actualizar" dos veces en un dia.

- **Un lanzamiento Latest, al fin.** Cada lanzamiento de esta bifurcacion se publico como pre-lanzamiento, asi que la pagina de releases de GitHub mostraba una pared de builds con el mismo nombre y ninguna insignia de "Latest" entre ellos, y la direccion que pide el mas nuevo (`/releases/latest`) no respondia nada. El build mas nuevo es ahora el unico lanzamiento Latest de la pagina, su APK con el nombre de la version (`MH4U-2.2.1.apk`): lo que tocas es lo que obtienes, y ningun par de lanzamientos comparte nombre de archivo en las Descargas de tu telefono.
- **La busqueda de actualizaciones dentro de la app mira el repositorio correcto ahora.** Preguntaba al repositorio del autor original - donde las versiones de esta bifurcacion nunca aparecen - y su aviso de "nueva version" apuntaba ahi tambien. Ambos apuntan ahora al lanzamiento Latest de esta bifurcacion, y una busqueda que compara versiones por fin puede ver uno.
- **La comprobacion de firma dice la verdad sobre este build.** El aviso de "no es la version oficial" comparaba la firma de tu APK contra la clave del autor original, asi que cada build de esta bifurcacion se llamaba a si mismo no-oficial y te mandaba a instalar desde otro lado - la trampa misma que mantuvo un telefono en 2.1.1. Ahora comprueba la clave propia de este build, y el enlace de descarga de la pagina Acerca de va a los releases de esta bifurcacion (el credito del autor queda donde debe estar).

## Espanol (2.2.0)

La capa ReShade se fue por completo, a tu palabra, reemplazada por la cadena de imagen propia de la app - sin formato de sombreados que traducir, sin importaciones, sin mercado: todo es un ajuste de primera ahora.

- **La cadena de imagen (nueva)**: nuestro propio desenfoque de profundidad (blur separable a mitad de tamano, el HUD de caza nunca desenfocado, filas de fuerza y foco), FXAA (una pasada tras el escalado) y la claridad del juego (contraste local en la pasada de color - casi no cuesta). El Bloom, el desenfoque de movimiento, la Profundidad de campo, el blur radial y la calina del motor siguen a su lado, como estaban.
- **Los filtros (los que pediste)**: la fila de filtro de escalado gano **Bilineal nitido**, **Vecino mas cercano**, **Catmull-Rom**, **MMPX**, **xBRZ** y **Anime4K** - implementaciones nuestras de esos algoritmos publicos, junto a FSR 1 y SGSR 1. FSR 1 conserva su fila de nitidez.
- **El pixel roto a menor resolucion 3D, arreglado**: la imagen se dibuja en un buffer alineado a multiplos enteros del tamano propio del juego antes de escalarse a la ventana - el temblor de un pixel al 50-80% se fue (y el Bilineal nitido sostiene la grilla tambien).
- **La generacion de cuadros gano el slot del complemento**: la incluida sigue (Simple, x2); a su lado, un **ABI C documentado** (cuatro llamadas, en el lsfg.h de la app) permite que una build de una biblioteca abierta de generacion (liblsfg.so en la carpeta de usuario) dibuje x2/x3/x4 - con las palabras honestas en la fila: sin biblioteca, nada cambia; una que no hable el ABI se rechaza con sus propias palabras.
- **El HDR se fue** (las filas y claves del lado PC), como pediste - inutil en la ventana de esta app.
- **Trazado de rayos: rechazado con honestidad, no fingido.** Necesita el buffer de profundidad del juego, y el renderizador en que se basa la app no entrega la profundidad al lado de la imagen - un reflejo se construiria sobre una profundidad que no puede leer. La fila lo dice exactamente, y senala lo que SI es real: la luz propia del motor, el desenfoque propio, la claridad.
- **Mejor para Mali**: el desenfoque corre a mitad de tamano, la claridad va en una pasada que ya corre, los kernels son una pasada cada uno - y apagado es cero dibujos, siempre.

## 2.1.2

You said it didn't work. You were right - and it was worse than you knew. Ten real bugs, all fixed, all proven.

- **"The ReShades do not work" - the big one.** A shader that draws into its own buffer (the bundled Depth of Field, the official pack's Deband - any multi-pass shader) never ran a single pass: the buffers those shaders declare were parsed and then **never created**, so every pass that needed one was silently skipped. Fixed: the buffers are created now, at the size the shader asks for (a shader can say `BUFFER_WIDTH / 4` and get a quarter-size buffer - that expression could not even be folded before, its parser was broken too).
- **The lag had a cause, and it was not your phone.** With the buffers never created, Depth of Field was costing you frame-generation headroom while drawing nothing. It now really runs - and it runs at a quarter of the picture, as it was always meant to (a buffer sized `BUFFER_WIDTH / 4`, a lighter ring). Your own log showed 24 FPS with it on and the settings' Brightness/Gamma rows doing its job for free; turn Depth of Field on now and the chain that actually draws costs its honest quarter-size price, off costs zero.
- **"Didn't work" on Import - my fault, twice.** The 2.1.1 edit that cleaned the interface accidentally deleted the whole Import block - the row and its result reader never shipped, so files landed and nothing ever read them. Rebuilt: the Import row is back, and coming back from the picker **reloads the shaders onto the page at once** - no restart, ever, for imports or downloads.
- **"The market does not work either" - it truly did not.** The download went through an API that refuses a request with no browser name attached (Java sends none by default) - it failed silently and the plate said "Done" over a 403. Fixed: the direct download host, a real app name on the request, and **a failure now holds its actual words on the plate** - "Failed: HTTP 403" instead of "Done". The files then reload live, same as an import.
- **"It just takes you to the website and shuts down"** - that is Android itself: the browser opened over the game and the system killed the game for the memory (your log shows the two signal-9 kills, 546-549 MB resident). Not fixable from inside the app - the browse rows now say so: **save first, Android may close the game for the browser**.
- **Management, at last.** The ReShade page lists every loaded shader file with its technique count, and each has a **Remove** row - delete what you don't want, right on the phone, no PC needed - plus a **Reload the shaders** row for files added or removed by hand.
- **Your settings stopped scrambling.** Shader on/off was saved by position in the list - import five files and "on" pointed at a different shader, your sliders re-mapped to another shader's values. Saved **by name** now (`dof.fx/DoF`), with the old keys still honoured so your current save keeps meaning.
- **The page tells the truth now.** Every technique shows its real state - "1 pass(es) ready" or the compiler's own words for the failure - and only failures are shown; a clean chain shows nothing. (The one honest remaining refusal: NGLighting's reflection pass writes 5 targets and your GPU's MRT cap is 4 - it says exactly that on its row.)
- **And crosire's own UIMask taught the translator three more real forms** (a namespaced `tex2D(Backup, ...)`, namespaced uniforms read bare, and a `cond ? scalar : vector` ternary) - the whole pack now compiles clean, every technique, under the phone's own strict profile.

**Proven at the end**: every shader in the corpus - ours, the bundled Depth of Field, and all five of crosire's official pack - passes 19/19 emitted blocks under the real compiler; the whole tree compiles clean; the panel model checks green; and a **double reload of the same folder is byte-identical** (no duplicate techniques, no double-run) - that is the path an import, a download, and a Remove all take now.

## Espanol (2.1.2)

Dijiste que no funcionaba. Tenias razon - y era peor de lo que parecia. Diez errores reales, todos arreglados, todos probados.

- **"Los Reshades no funcionan" - el gordo.** Un sombreado que dibuja en su propio buffer (la Profundidad de campo incluida, el Deband del paquete oficial - cualquier sombreado de varias pasadas) no corria NI UNA pasada: esos buffers se declaraban y **nunca se creaban**, asi que cada pasada que los necesitaba se saltaba en silencio. Arreglado: los buffers se crean ya, al tamano que el sombreado pide (un sombreado puede decir `BUFFER_WIDTH / 4` y recibir un buffer de un cuarto - esa expresion ni siquiera se podia plegar antes, su lector estaba roto).
- **El retraso tenia causa, y no era tu telefono.** Con los buffers sin crear, la Profundidad de campo te gastaba hueco de generacion de frames dibujando nada. Ahora corre de verdad - y a un cuarto de la imagen, como siempre debio (un buffer de `BUFFER_WIDTH / 4`, un anillo mas ligero). Tu propio registro mostraba 24 FPS con ella encendida mientras las filas de Brillo/Gamma hacian su trabajo gratis; enciendela ahora y la cadena que de verdad dibuja cuesta su precio honesto de cuarto, apagada cuesta cero.
- **"No funciono" en Importar - culpa mia, dos veces.** La edicion 2.1.1 que limpio la interfaz borro de paso el bloque entero de Importar - la fila y su lector de resultado nunca salieron, los archivos llegaban y nada los leia. Reconstruido: la fila Importar esta de vuelta, y al volver del selector **los sombreados se recargan en la pagina al momento** - sin reiniciar, nunca, para importaciones ni descargas.
- **"El mercado tampoco funciona" - de verdad no funcionaba.** La descarga iba por una API que rechaza una peticion sin nombre de navegador (Java no envia ninguno por defecto) - fallo en silencio y el cartel decia "Hecho" sobre un 403. Arreglado: el host directo de descarga, un nombre real de app en la peticion, y **un fallo ahora deja sus palabras en el cartel** - "Fallo: HTTP 403" en vez de "Hecho". Los archivos se recargan en vivo, igual que una importacion.
- **"Te lleva a la web y se apaga"** - eso es el propio Android: el navegador se abrio sobre el juego y el sistema mato al juego por la memoria (tu registro muestra las dos muertes por senal 9, 546-549 MB residentes). No se puede arreglar desde dentro de la app - las filas de navegacion ahora lo dicen: **guarda primero, Android puede cerrar el juego por el navegador**.
- **Gestion, por fin.** La pagina de ReShade lista cada archivo de sombreado cargado con su numero de tecnicas, y cada uno tiene una fila **Quitar** - borra lo que no quieras, en el telefono, sin PC - mas una fila **Recargar los sombreados** para archivos anadidos o quitados a mano.
- **Tus ajustes dejaron de revolverse.** El encendido/apagado se guardaba por posicion en la lista - importa cinco archivos y tu "on" apuntaba a otro sombreado, tus controles se remapeaban a valores de otro. Ahora se guarda **por nombre** (`dof.fx/DoF`), honrando las claves viejas para que tu guardado actual siga significando lo mismo.
- **La pagina dice la verdad ahora.** Cada tecnica muestra su estado real - "1 pasada(s) lista(s)" o las palabras propias del compilador por el fallo - y solo los fallos se muestran; una cadena limpia no muestra nada. (La unica negativa honesta que queda: la pasada de reflejos de NGLighting escribe 5 objetivos y el tope MRT de tu GPU es 4 - dice exactamente eso en su fila.)
- **Y el propio UIMask de crosire enseno al traductor tres formas reales mas** (un `tex2D(Backup, ...)` con espacio de nombres, uniformes con espacio de nombres leidos sin prefijo, y un ternario `cond ? escalar : vector`) - el paquete entero compila limpio, cada tecnica, bajo el perfil estricto del telefono.

**Probado al final**: cada sombreado del corpus - los nuestros, la Profundidad de campo incluida, y los cinco del paquete oficial de crosire - pasa 19/19 bloques emitidos bajo el compilador real; el arbol entero compila limpio; el modelo del panel verifica en verde; y **una doble recarga de la misma carpeta es identica** (sin tecnicas duplicadas, sin doble corrida) - ese es el camino que una importacion, una descarga y un Quitar toman ahora.

## 2.1.1

You said four things. All four answered.

- **"Bloated with useless tone shit - remove it, clean interface."** Gone: the Tone + Vignette pair is out of the bundle (the Brightness/Gamma/saturation rows do the same with zero cost), its old copy is deleted from your fx folder at this update's first start, the three status lists that said nothing (one OK row per shader, per file, six log lines) are replaced by NOTHING when things work - and the compiler's own words, under the broken shader itself, when they don't. The page is one toggle, its sliders, Import, Get the pack, four browse rows.
- **"What do I even import? No instructions."** Now in the app, on the Import row's own help: WORKS - a `.fx` of the ReShade format, or a `.zip` pack (its `.fx`, its `.fxh` headers, its `.png` pictures taken out, folders flattened). NOT - Windows installers (`.exe`), presets alone (`.ini`), `.dds`. WHERE - the user/fx folder, live on the page. And the honest limit: a shader that reads the game's depth buffer runs on the contrast stand-in (this app layer has no depth buffer).
- **"Add a marketplace."** The ReShade page's Get the official pack row: crosire's own shaders (Daltonize, Deband, DisplayDepth, LUT, UIMask - the format's authors' pack) download in one tap and land where Import puts things. Under it, four browses in the phone's browser: ShaderScope's registry, the ReShade forum's shader repository, Nexus Mods' Monster Hunter section, ModDB's Monster Hunter pages - each says to bring the `.zip` back through Import.
- **"How does it even work? Add the actual ReShade engine core."** The honest answer, now written in the app's own help: this is a full port of ReShade's effect runtime to Android - the same `.fx` format, translated to your phone's GLSL and run on the game's own picture. The Windows injector itself cannot run on Android: there is no D3D to hook, no process to inject into - the app IS the renderer here, so the runtime lives inside it and reads the picture directly. What that means for you: any shader of the format works the same way it does on PC, minus the depth buffer.
- **Proven against the authors' own shaders**: crosire's official pack now runs through the whole chain - and it found two real gaps, both fixed: the `.xxx` swizzle form (their DisplayDepth uses it; the translator only knew `.rrr`) and texture pictures (`source="lut.png"` - a LUT's colour table - were parsed and dropped; they now load through the same PNG library the game's textures use, and the Import takes them out of a pack). Every technique of every shader - ours and theirs - compiles clean under the phone's own strict profile.
- **The main problem is optimization - so compile is on-demand now**: a big pack no longer pays for its every shader at the start. Only what you turn on compiles (what you had on at the start still compiles at the start); a toggle compiles its own shader once. Off stays free.

## Espanol (2.1.1)

Dijiste cuatro cosas. Las cuatro respondidas.

- **"Inflado con mierda de tono - quitala, interfaz limpia."** Fuera: la pareja Tono + Vineta sale del paquete (las filas de Brillo/Gamma/saturacion hacen lo mismo a coste cero), su copia vieja se borra de tu carpeta fx al primer arranque de esta actualizacion, y las tres listas de estado que no decian nada (una fila OK por sombreado, por archivo, seis lineas de registro) se reemplazan por NADA cuando todo funciona - y las palabras propias del compilador, bajo el sombreado roto, cuando algo falla. La pagina queda: un interruptor, sus controles, Importar, Bajar el paquete, cuatro filas de navegacion.
- **"Que importo siquiera? Sin instrucciones."** Ahora en la app, en la ayuda de la propia fila Importar: SIRVE - un `.fx` del formato ReShade, o un paquete `.zip` (se sacan sus `.fx`, sus cabeceras `.fxh`, sus imagenes `.png`; las carpetas se aplanan). NO - instaladores de Windows (`.exe`), presets solos (`.ini`), `.dds`. DONDE - la carpeta user/fx, en vivo en la pagina. Y el limite honesto: un sombreado que lea el buffer de profundidad del juego corre con el sustituto de contraste (esta capa de la app no tiene buffer de profundidad).
- **"Anade un mercado."** La fila Bajar el paquete oficial de la pagina ReShade: los sombreados del propio crosire (Daltonize, Deband, DisplayDepth, LUT, UIMask - el paquete de los autores del formato) se descargan con un toque y quedan donde Importar deja las cosas. Debajo, cuatro navegaciones en el navegador del telefono: el registro de ShaderScope, el repositorio de sombreados del foro de ReShade, la seccion Monster Hunter de Nexus Mods, las paginas de Monster Hunter de ModDB - cada una dice que traigas el `.zip` de vuelta con Importar.
- **"Como funciona? Anade el nucleo del motor de ReShade."** La respuesta honesta, ahora escrita en la ayuda de la app: esto es un port completo del runtime de efectos de ReShade a Android - el mismo formato `.fx`, traducido al GLSL de tu telefono y ejecutado en la propia imagen del juego. El inyector de Windows no puede correr en Android: no hay D3D que enganchar ni proceso donde inyectarse - aqui la app ES el renderizador, asi que el runtime vive dentro y lee la imagen directamente. Lo que significa para ti: cualquier sombreado del formato funciona igual que en PC, menos el buffer de profundidad.
- **Probado contra los sombreados de los propios autores**: el paquete oficial de crosire corre ahora por toda la cadena - y encontro dos huecos reales, ambos arreglados: la forma de swizzle `.xxx` (su DisplayDepth la usa; el traductor solo conocia `.rrr`) y las imagenes de textura (`source="lut.png"` - la tabla de colores de un LUT - se parseaban y se tiraban; ahora cargan por la misma libreria PNG que las texturas del juego, y Importar las saca de un paquete). Cada tecnica de cada sombreado - los nuestros y los suyos - compila limpio bajo el perfil estricto del telefono.
- **El problema principal es la optimizacion - la compilacion ahora es a pedido**: un paquete grande ya no paga por cada uno de sus sombreados al arranque. Solo lo que enciendes compila (lo que tenias encendido al arrancar sigue compilando al arranque); un interruptor compila su propio sombreado una vez. Apagado sigue siendo gratis.

## 2.1.0

The release the last one promised: the ReShade FX chain now takes the real shaders, from the real packs, and loads what you bring it.

- **Every bundled shader compiles clean - verified against the phone's own rules.** The whole corpus - the eight SweetFX-class shaders and the six-pass RTGI-class NGLighting suite (G-buffer, both spatial filters, the SSSR reflection ray march, the temporal filter, both tonemaps), plus the two new bundled ones below - passes a real GLSL compiler with zero errors, checked in the same strict profile the driver uses. A shader that slips through now shows the compiler's own words on its STATUS row in the settings instead of a silent black screen.
- **New bundled shaders: Depth of Field (rewritten honest) and Tone + Vignette.** DoF by contrast-proxy - the sharp near field stays byte-for-byte, the smooth far field takes the blur, quarter-res like the app's own bloom. Tone a gentle S-curve with a grade; Vignette the lens's own falloff. Both land in your fx folder on the first run, both a technique toggle + sliders of their own.
- **IMPORT: your own shaders, from the phone's own picker.** The ReShade page's new Import row opens the file picker over the game: a `.fx` of the format, or a `.zip` pack with `.fx` files in it (the packs' own nested folders flattened), copied into the app's fx folder and loaded at once - the FILES list shows what landed, each with its techniques and its state. The bundled files are never overwritten by an import of a different name. A pack whose shader needs its `.fxh` headers brings them too.
- **The translator grew the last hard rules of the format**: scalar swizzles (`X.r` on a float), bool-into-float operands (`mask` in a `min`), a scalar argument widened to a vector parameter (`Tonemapper(lum(...))`), int parameters fed a bare number, declaration continuations (`vec4 Min = vec4(1e+7), Max = 0.0;`), overload sets (`InvTonemapper(float3)` beside `InvTonemapper(float)`), macros at a line start, component-wise bvec logic. Each rule was forced by a real shader's real compile error, each proven by re-judging the whole corpus.
- **A real bug the new whole-tree check caught and killed**: the ReShade page's status rows were written to a field that did not exist - three sites, never compiled before this check, fixed.
- **Behind the scenes, the same three promises**: the chain runs once per game frame, on the internal picture before the upscaler; off costs nothing; every format it reads is the documented ReShadeFX one, no ReShade shader copied (those licences forbid it - the bundled ones are written fresh for this port).

## Espanol (2.1.0)

La version que la anterior prometio: la cadena ReShade FX ahora toma los sombreados de verdad, de los paquetes de verdad, y carga lo que le traigas.

- **Cada sombreado incluido compila limpio - verificado con las reglas del propio telefono.** El corpus entero - los ocho sombreados tipo SweetFX y la suite NGLighting de seis pases (G-buffer, ambos filtros espaciales, la marcha de rayos SSSR, el filtro temporal, ambos tonemaps), mas los dos nuevos de abajo - pasa un compilador GLSL real con cero errores, en el mismo perfil estricto del driver. Un sombreado que se escape ahora muestra las palabras del compilador en su fila de ESTADO en los ajustes, no una pantalla negra en silencio.
- **Sombreados incluidos nuevos: Profundidad de campo (reescrita honesta) y Tono + Vineta.** DoF por contraste - el campo cercano y nitido queda byte a byte, el campo liso lejos toma el desenfoque, a un cuarto de resolucion como el bloom propio. Tono una curva S suave con un grado; Vineta el propio fallo de la lente. Ambos quedan en tu carpeta fx al primer arranque, cada uno su interruptor y sus controles.
- **IMPORTAR: tus propios sombreados, desde el selector del telefono.** La nueva fila Importar de la pagina ReShade abre el selector sobre el juego: un `.fx` del formato, o un paquete `.zip` con archivos `.fx` dentro (las carpetas anidadas de los paquetes se aplanan), copiado a la carpeta fx de la app y cargado al momento - la lista de ARCHIVOS muestra lo que llego, cada uno con sus tecnicas y su estado. Los incluidos nunca se sobreescriben con una importacion de otro nombre. Un paquete cuyo sombreado necesita sus cabeceras `.fxh` las trae tambien.
- **El traductor gano las ultimas reglas duras del formato**: swizzles de escalares (`X.r` en un float), operandos bool-entre-float (`mask` en un `min`), un argumento escalar ensanchado a un parametro vector (`Tonemapper(lum(...))`), parametros int con un numero pelado, continuaciones de declaracion (`vec4 Min = vec4(1e+7), Max = 0.0;`), conjuntos de sobrecarga, macros al inicio de linea, logica bvec componente a componente. Cada regla la forzo un error real de un sombreado real, cada una probada volviendo a juzgar el corpus entero.
- **Un error real que la nueva comprobacion del arbol completo cazo y mato**: las filas de estado de la pagina ReShade escribian un campo que no existia - tres puntos, nunca compilados antes de esta comprobacion, corregidos.
- **Detras de escena, las mismas tres promesas**: la cadena corre una vez por frame del juego, en la imagen interna antes del escalador; apagada no cuesta nada; todo lo que lee es el formato ReShadeFX documentado, sin copiar sombreado de ReShade (esas licencias lo proiben - los incluidos se escriben frescos para este puerto).

## 2.0.0-g100

You said it plainly: "Did not work. Remove whatever garbage that is, instead port ReShade itself." Done exactly - both halves.

- **The fake-GI chain is GONE.** All of it: the 660-line topfx_gi.cpp, its eleven call sites in the scalers and the settings, its samplers inside FSR's EASU and SGSR shaders. The whole-tree search for any trace returns nothing. Whatever you saw wrong with it, you will not see again, because it is no longer there.
- **ReShade FX is ported - the format itself, not a look-alike.** A reader and runtime written for this port from the documented ReShadeFX shader format: the `.fx` files ReShade loads, with their techniques, passes, uniforms and their UI annotations (`ui_type`, `ui_label`, `ui_min/max`), `#define` macros, `ReShade::` namespaced samplers, negative slider ranges, the `tex2D`/`lerp`/`saturate` intrinsics, functions that call their own helpers - all parsed, all translated to the phone's own GLSL ES 3.2. Any `.fx` file of that format dropped in the app's fx folder loads at the next start. (No ReShade shader is copied - those licences forbid redistribution - the bundled ones are written fresh for this port, as the settings have said since 1.3.14.)
- **Mali-safe by construction.** Precision fixed highp (the banding the G100 showed at half precision), no texture formats the G57 lacks, no bindless anything, one fragment pass per step, and every shader the runtime emits checked against the same rules that caught the screen shader's three compile strikes - the checks run in the build, not after.
- **Depth of Field shipped** (fx/dof.fx): the honest form of it, said plainly - the app layer has no depth buffer (that lives in the renderer), so the focus comes from the picture's own contrast: the sharp things near you stay untouched, the smooth far field takes the blur, and the wrap lands where the far ground meets the bright. The numbers from the model the shader follows, at the defaults: the monster beside you **+0.0** (crisp, byte for byte), the lava's rim **+0.0**, the far ground 15 px out **+14/255** of the lava's warm wrap, 30 px out unchanged. If you want it stronger or wider, the two sliders under it do exactly that; if the FPS dips, the blur runs at a quarter of the picture (the app's own bloom's trick) and each step is 8 taps.
- **A separate option, off as it comes.** Its own page in the settings (Graphics, ReShade FX), its own section in the ini ([ReShade]), master toggle + one toggle a shader + one slider a value. Off: nothing runs, nothing costs.
- **"A clear difference between display vs internal" - you are right, and now it is answered.** The FSR upscaler and the bloom have always run on the DISPLAY side, after the game's picture was already made; the ReShade chain runs on the INTERNAL picture, before the scale - what the shaders see is the game's own pixels, and what they do to it is then upscaled as part of the picture, not stamped over the screen. That is the difference you were seeing, now with a place to put things: internal FX on the FX page, display-side scaling where it always was.
- **Performance kept in mind**: the chain runs ONCE per game frame (gated on the picture, the same gate design that fixed 1.3.17's per-present recompute), the blur at quarter res, one fullscreen triangle a pass. The framegen path shares the enhanced picture between the game frame and the made picture - no double work, no flicker.

The depth twin (real occlusion for the FX chain too) stays the honest limit: without the renderer's depth buffer the focus is contrast-based. When the renderer side grows a depth share, the same page gets the true thing.

## Espanol (2.0.0)

Lo dijiste claro: "No funciono. Quita esa basura y porta ReShade de verdad." Hecho - las dos mitades.

- **La cadena de GI falsa SE FUE.** Todo: el topfx_gi.cpp de 660 lineas, sus once puntos de uso en los escaladores y los ajustes, sus samplers dentro de EASU y SGSR. La busqueda de cualquier rastro en todo el arbol no devuelve nada.
- **ReShade FX portado - el formato mismo, no un parecido.** Un lector y un runtime escritos para este puerto desde el formato documentado de sombreados ReShadeFX: los archivos `.fx` con sus tecnicas, pases, uniformes y sus anotaciones de interfaz, macros `#define`, samplers con el espacio de nombres `ReShade::`, rangos negativos, las intrinsecas `tex2D`/`lerp`/`saturate`, funciones que llaman a sus propias ayudas - todo leido, todo traducido al GLSL ES 3.2 del telefono. Cualquier `.fx` de ese formato que dejes en la carpeta fx de la app se carga al reiniciar.
- **Seguro para Mali por construccion.** Precision fijada, sin formatos que tu GPU no tiene, un pase por paso, y cada sombreado comprobado con las mismas reglas que cazaron las tres fallas del sombreador de pantalla.
- **Profundidad de campo incluida** (fx/dof.fx): la forma honesta - la capa de la app no tiene buffer de profundidad, asi que el enfoque viene del contraste de la propia imagen: lo detallado cerca de ti queda intacto, el campo liso de lejos toma el desenfoque. Los numeros del modelo, con los valores por defecto: el monstruo a tu lado **+0.0** (nítido, byte a byte), el borde de la lava **+0.0**, el suelo lejos a 15 px **+14/255** del envoltorio calido de la lava. Dos controles lo suben o lo ensanchan.
- **Una opcion aparte, apagada de fabrica.** Su propia pagina en los ajustes (Graficos, ReShade FX), su propia seccion en el ini, un interruptor maestro + uno por sombreado + un control por valor.
- **"Diferencia clara entre pantalla e interno" - tienes razon, y ahora tiene respuesta.** El escalado FSR y el bloom corrieron siempre en el lado de la PANTALLA; la cadena ReShade corre en la imagen INTERNA, antes del escalado - lo que los sombreados ven son los pixeles propios del juego.
- **Rendimiento en mente**: la cadena corre UNA vez por frame del juego, el desenfoque a un cuarto de resolucion, un triangulo por pase. El camino de framegen comparte la imagen mejorada entre el frame del juego y la generada - nada de doble trabajo, nada de parpadeo.

El gemelo de profundidad sigue siendo el limite honesto: sin el buffer de profundidad del renderer, el enfoque se basa en el contraste.

## 1.3.17-g100

Your log named four faults. All four, read line by line, all four fixed.

- **"Failed" - the third strike, and this one was mine.** Your log's lines 48-49:
  `S0027: Cannot modify an input variable`, twice, then `target pictures' programs: no / no`.
  The 1.3.16 fix DECLARED the glow's varying but kept the 1.3.2 code that WRITES it - and a
  fragment shader may not write a varying, a fact every textbook states and your new Mali
  r32p1 compiler enforces where the driver before it did not even get that far. The write
  itself is now gone: the glow's coordinate is a local variable, passed to the colour filter
  as a parameter. Nothing is written, nothing needs declaring, and a hardened compose-check
  of all five shader variants enforces exactly the two rules your driver struck on (no
  identifier used before declared, no write to any declared input).
- **"Performance tanking" - the chain ran per PRESENTED frame, not per game frame.** Your
  log's numbers: 28.6 FPS shown of 60, p99 64.9 ms, and framegen's made pictures 14.41 ms of
  GPU each until framegen shut itself off ("the game fell behind... 52.5 ms a frame"). The
  bounce was recomputed on every fsr1 draw - 120 times a second on your screen, on framegen's
  made pictures too. It is now computed once per presented frame (a serial the app bumps once
  a present) and reused within it: your made picture and the double-show of a frame on the
  120 Hz screen share one bounce. The quarter-res chain costs a fraction of what it did.
- **"Flickering" - two cadences, one screen.** The real frames recomputed the bounce fresh;
  framegen's made pictures sampled the stale one; the alternation read as flicker at 120 Hz.
  One bounce per present, and the two cadences are one.
- **"Only makes the screen bright, no visual change" - measured, then retuned.** On the bench
  scene: the default reach 2.89 spread the wrap so wide it landed as a veil - +0.6/255 on a
  wall 40 px from the lava, +0.1 on flat ground: "brighter, nothing moved". At reach 1.5 the
  same energy lands where the light falls: +9.5 to +13.4 at the lava's rim, +3.2 at the wall,
  +0.1 flat ground unchanged. Defaults retuned: strength 60 -> 40, radius 65 -> 50 (reach
  2.89 -> 1.5), the sliders' own defaults aligned to match. Your saved values still apply -
  move the radius slider once to feel the difference between veil and wrap.

The depth twin (the real occlusion term) is still the honest limit of the effect: until it
ships, the geometry runs on the light's own luma, as the settings screen has said since
1.3.15. What you should SEE now is a light-wrap around bright sources - a torch's glow
spilling onto the floor beside it - at a fraction of 1.3.16's cost, with no flicker.

## Espanol (1.3.17)

Tu registro nombro cuatro fallas. Las cuatro, leidas linea por linea, las cuatro arregladas.

- **"Fallo" - el tercer golpe, y este fue mio.** Lineas 48-49 de tu registro: `S0027: Cannot
  modify an input variable`, dos veces, y luego `target pictures' programs: no / no`. El
  arreglo de la 1.3.16 DECLARO el varying del brillo pero dejo el codigo de la 1.3.2 que lo
  ESCRIBE - y un sombreador de fragmentos no puede escribir un varying, algo que el compilador
  r32p1 nuevo de tu Mali si exige. La escritura misma ya no existe: la coordenada del brillo
  es una variable local, pasada al filtro de color como parametro. Nada se escribe, nada se
  declara, y una verificacion endurecida de las cinco variantes aplica exactamente las dos
  reglas en las que tu controlador golpeo.
- **"Rendimiento por el suelo" - la cadena corrio por frame PRESENTADO, no por frame de
  juego.** Los numeros de tu registro: 28.6 FPS de 60, p99 64.9 ms, y las imagenes generadas de
  framegen 14.41 ms de GPU cada una hasta que framegen se apago solo. El rebote se recomputaba
  en cada dibujo de fsr1 - 120 veces por segundo, en las imagenes generadas tambien. Ahora se
  computa una vez por frame presentado y se reusa dentro de el.
- **"Parpadeo" - dos cadencias, una pantalla.** Los frames reales recomputaban el rebote
  fresco; las imagenes generadas muestreaban el viejo; la alternancia se leia como
  parpadeo a 120 Hz. Un rebote por presentacion, y las dos cadencias son una.
- **"Solo hace la pantalla mas brillante, sin cambio visual" - medido y reajustado.** En la
  escena del banco: el alcance 2.89 por defecto extiende el envoltorio tan lejos que cae como
  un velo - +0.6/255 en una pared a 40 px de la lava, +0.1 en suelo plano. Al alcance 1.5 la
  misma energia cae donde cae la luz: +9.5 a +13.4 en el borde de la lava, +3.2 en la pared,
  +0.1 en suelo plano sin cambio. Por defecto reajustados: fuerza 60 -> 40, radio 65 -> 50.

El gemelo de profundidad (el termino real de oclusion) sigue siendo el limite honesto del
efecto. Lo que DEBERIAS ver ahora es un envoltorio de luz alrededor de las fuentes brillantes
- el brillo de una antorcha derramandose en el suelo al lado - a una fraccion del costo de la
1.3.16, sin parpadeo.

## 1.3.16-g100

Your log, read line by line: two different faults, both named, both fixed.

- **"Game broke" - the shader, dead on your new driver**: your log's lines 48-50 say it flat:
  `a target picture's shader: 0:45: L0002: Undeclared variable 'v_glow_at'`, twice, then
  `target pictures' programs: GL_TEXTURE_2D no, GL_TEXTURE_EXTERNAL_OES no`. A 1.3.2-era line
  assigns the glow's varying unconditionally while declaring it only in the colour-filter
  variant; your phone's Mali-G57 took a driver update (r32p1) on Dec 9, and the new compiler
  rejects what the old one let slide - both screen programs died and no screen could draw.
  Not a 1.3.15 regression, but 1.3.15 was the first version you ran on the new driver, so it
  was 1.3.15 that broke. The declaration now rides in every one of the four fragment
  variants; all four compose clean with the assignment after the declaration.
- **"Still does not work" - your path was the one I never proved on device**: your screen
  (1594x700) is SMALLER than the picture (1632x720), so your phone runs the native-resolution
  path - and on that path 1.3.15 fed the imported frame image straight to the indirect chain
  and then drew the result through a copied view whose GL name still pointed at the ORIGINAL
  image: the chain ran (your log, line 126: `the indirect chain ran: 1200x720 at quarter
  300x180`) and its result never reached the screen. The path is rebuilt on the same machinery
  the scalers use: the view drawn upright into the app's own picture, the bounce computed from
  and added to THAT, the enhanced picture drawn as a plain texture. No imported image in the
  chain, no stale views.
- **A third bug the re-proof caught in my own fix**: the no-dynamic-indexing rewrite of the
  prep pass (Mali-safety) skipped the centre test in its anchor search - the wrong anchor and
  slopes in 1,217 of 19,683 windows. Caught by a brute-force cross-check against the CPU
  proof, fixed to the true scan order, re-proven IDENTICAL over every window; the bench's four
  laws hold unchanged (orange 41.8/255 decaying ~40 px, the cool aura B 18.2/255, the lava
  itself +0.0, smooth).
- The chain also became self-contained (its own GL state saved and restored on every exit, so
  no path can leak it into SDL's renderer) and the no-scaler path no longer computes the
  bounce twice (the frame's result is passed through: half the cost).

## Espanol (1.3.16)

Tu registro, leido linea por linea: dos fallas distintas, ambas dichas, ambas arregladas.

- **"El juego se rompio" - el sombreador, muerto en tu controlador nuevo**: las lineas 48-50
  de tu registro lo dicen plano: `L0002: Undeclared variable 'v_glow_at'`, dos veces, y despues
  `GL_TEXTURE_2D no, GL_TEXTURE_EXTERNAL_OES no`. Una linea de la 1.3.2 asigna el varying del
  brillo sin declararlo mas que en la variante del filtro de color; el Mali-G57 de tu telefono
  tomo una actualizacion del controlador (r32p1) el 9 de diciembre, y el compilador nuevo
  rechaza lo que el viejo toleraba - los dos programas de pantalla murieron y ninguna pantalla
  podia dibujarse. No fue una regresion de la 1.3.15, pero la 1.3.15 fue la primera version
  que corriste con el controlador nuevo. La declaracion ahora va en las cuatro variantes del
  sombreador, todas compuestos limpios.
- **"Sigue sin funcionar" - tu camino era el que nunca probe en el telefono**: tu pantalla
  (1594x700) es MAS PEQUENA que la imagen (1632x720), asi que tu telefono usa el camino de
  resolucion nativa - y en ese camino la 1.3.15 le dio la imagen importada a la cadena y luego
  dibujo el resultado por una vista copiada cuyo nombre GL apuntaba a la imagen ORIGINAL: la
  cadena corrio (tu registro, linea 126) y su resultado nunca llego a la pantalla. El camino
  esta reconstruido con la misma maquinaria de los escaladores: la vista derecha en la imagen
  propia, el rebote computado de y sumado a ESA, la imagen mejorada dibujada como textura
  comun. Sin imagen importada en la cadena, sin vistas viejas.
- **Un tercer error que la re-prueba atrapo en mi propio arreglo**: la reescritura sin indices
  dinamicos del pase de preparacion salto la prueba del centro en la busqueda del ancla - el
  ancla y las pendientes equivocadas en 1.217 de 19.683 ventanas. Atrapado por una
  verificacion exhaustiva contra la prueba de CPU, corregido al orden de escaneo real,
  re-probado IDENTICO en todas; las cuatro leyes del banco se cumplen igual.
- La cadena tambien se volvio autocontenida (su propio estado GL guardado y devuelto en toda
  salida) y el camino sin escalador ya no computa el rebote dos veces (la mitad del costo).

## 1.3.15-g100

The 'does not work' owned, the fake replaced, the port made real.

- **The bug, found and said plainly**: the 1.3.14 toggle only ever ran inside the SGSR upscale
  path. Your default (Upscale = FSR 1) never reached it - the switch did nothing at your
  settings. The chain now runs on EVERY path: fused into FSR 1's EASU pass (the default),
  fused into SGSR (as before), and added in place with one full-size pass when no scaler runs
  (smooth, native). The toggle does something at every setting now.
- **The algorithm, replaced with a real port**: the colour-only chain of 1.3.14 is superseded
  by a CRCGI-derived chain - CRCGI being the one GI shader on your list that is licensed to
  port (its author's honour-based licence: "use anything you want from this project to further
  your own projects"; the file's header and THIRD_PARTY_NOTICES carry the credit). No line of
  its code ships: what ports is the ALGORITHM - the deterministic fixed probe structure of its
  ProbeTableCore (the property you named: no random rays, no noise, no temporal history needed
  for stability), the plane-fit geometry reconstruction of its PS_Prep, the facing term of its
  ProbeWeight (a tap lends only insofar as its fitted surface faces the receiver), and the
  sky-chroma law of its SkyStateCalc.
- **Proven on the bench, twice over**: the same four laws as 1.3.14, held - the wall beside
  the lava takes orange decaying over ~40 px (41/255 at the edge: wider and stronger than
  1.3.14's 22), the cool aura lights its floor (B 18/255), the lava itself gains exactly 0.0,
  smooth (no rims, no rings) - and the independent visual review that failed 1.3.14's proof
  twice now passes all four questions ("fades smoothly over a wide span, no stairs or slab
  edges; halo a clean smooth gradient; band-free in the darks; emitters match exactly").
- **The licences, researched from the files**: CRCGI - honour-based, portable (ported, with
  credit). jebbyk's SSRT - AGPL-3.0, compatible if ever needed. AlucardDH's DH_UBER_RT -
  GPL-2.0 v2-only, NOT combinable with this GPLv3 port (its headers carry no "or later").
  ZenteonFX - the AGNYA licence, all rights reserved: not portable. RadiantGI - CC BY-ND: not
  portable. The ReShade core injector itself is BSD-3 and was never the blocker; the shader
  packs' own terms are what decide, and each was read from its own file this time.
- **What is still not here, said plainly**: the DEPTH. The CRCGI chain carries a depth term
  (u_depth_on) but the frame's depth buffer is not yet published beside the picture - the
  geometry reconstruction runs on the light's own luma field until the depth twin ships. The
  twin (the 3DS's D24S8 published as an R8 shared image at the same hand-over the colour
  picture takes, with its own lifecycle: holders, release, acquire) is designed and is the
  next work; until then nothing pretends to be depth-aware. The Winlator-style core selector
  stands as 1.3.14 said it: the game renderer is Vulkan-only by design.
- Khrone re-verified: on his 1.0.2.7 tip, zero commits behind.

## Espanol (1.3.15)

El 'no funciona' asumido, lo falso reemplazado, el porte hecho real.

- **El error, encontrado y dicho claro**: el interruptor de la 1.3.14 solo corria dentro del
  camino SGSR. Tu valor por defecto (Upscale = FSR 1) nunca lo alcanzaba. La cadena ahora corre
  en TODOS los caminos: fusionada en el pase EASU de FSR 1 (el predeterminado), fusionada en
  SGSR, y sumada en sitio con un pase a pantalla completa cuando ningun escalador corre.
- **El algoritmo, reemplazado por un porte real**: la cadena de solo color queda reemplazada
  por una derivada de CRCGI - el unico shader GI de tu lista con licencia para portar (la
  licencia basada en el honor de su autor; el credito va en el encabezado del archivo y en
  THIRD_PARTY_NOTICES). No se incluye ninguna linea de su codigo: lo que se porta es el
  ALGORITMO - las sondas fijas y deterministicas de su ProbeTableCore, la reconstruccion
  geometrica por ajuste de plano de su PS_Prep, el termino de orientacion de su ProbeWeight,
  y la ley de croma de cielo de su SkyStateCalc.
- **Probado en el banco, dos veces**: las cuatro leyes se cumplen - la pared junto a la lava
  toma naranja decayendo a lo largo de ~40 px (41/255, mas ancho y fuerte que los 22 de la
  1.3.14), el aura fria ilumina su suelo (B 18/255), la lava misma gana exactamente 0.0, suave
  - y la revision visual independiente que reprobo dos veces la prueba de la 1.3.14 ahora pasa
  las cuatro preguntas.
- **Las licencias, investigadas desde los archivos**: CRCGI - portable, portado con credito.
  SSRT - AGPL-3.0, compatible. DH_UBER_RT - GPL-2.0 solo-v2, NO combinable con este puerto
  GPLv3. ZenteonFX - AGNYA, todos los derechos reservados: no portable. RadiantGI - CC BY-ND:
  no portable. El nucleo de ReShade es BSD-3 y nunca fue el obstaculo.
- **Lo que todavia no esta, dicho claro**: la PROFUNDIDAD. La cadena lleva un termino de
  profundidad (u_depth_on) pero el buffer de profundidad del cuadro todavia no se publica junto
  a la imagen - la reconstruccion geometrica corre sobre el campo de luminancia hasta que el
  gemelo de profundidad llegue. El gemelo esta disenado y es el proximo trabajo; nada finge
  ser consciente de profundidad antes de eso.

## 1.3.14-g100

Screen-space indirect light - the researched, licence-honest first half of the RTGI ask (the
release notes of g100-60 carry the full text; the short form: no ReShade shader was ported -
iMMERSE/qUINT forbid redistribution and RadiantGI is BY-ND; the published bright-field bounce
was implemented for this port's GLES3 chain, fused into SGSR, proven on a CPU reference - all
four laws held, and the bench caught five real bugs first).

## Espanol (1.3.14)

Luz indirecta en pantalla - la primera mitad honesta del RTGI pedido (las notas de g100-60
llevan el texto completo; la forma corta: no se porto ningun sombreador de ReShade; el rebote
del campo brillante publicado se implemento para la cadena GLES3 de este puerto, fusionado en
SGSR, probado en una referencia CPU - las cuatro leyes se cumplieron y el banco atrapo cinco
errores reales primero).

## 1.3.13-g100

"Still needs polishing... the numbers still feel inaccurate... the visuals and texture are still
bad" - heard on all three, and each answered with research and measurement, not guesswork.

- **The damage formula, researched and honoured**: the community's measured MH4U pipeline is
  true raw x SHARPNESS x motion value x charge x crit(1.25/0.75) x defense x hitzone (Laxaria's
  bow guide, the GS damage writeups; sharpness raw multipliers red .50, orange .75, yellow 1.00,
  green 1.05, blue 1.20, white 1.32, purple 1.45). The VALUE we show was never the problem - it is
  read from the game's own per-region damage counters, the same numbers the game applies - but the
  SIZE ignored the biggest variable the player controls: the blade.
- **Our own sharpness algorithm** (the ask: "create its own algorithm"): no address in this game
  holds the blade's colour that any project has found, so the tier is DERIVED from the damage runs
  we already read - sharpness is the multiplier ON your hits, and a part's run against its own
  best says the tier, cut at the 4U multipliers' own midpoints. Three honest hits before a tier
  is said; before that the number stays silent rather than guess.
- **"Small or big depending on the damage AND the sharpness" - done**: the size is now the damage
  ladder TIMES the blade's band: a purple blade's numbers read ~1.4x a red blade's at the same
  damage (36 vs 48 px in the proof) - sharpen up mid-fight and your numbers visibly GROW as the
  gauge dulls them back down. A thin underglow in the gauge's own colour (red..purple) whispers
  the tier under the digits.
- **The texture, fixed at the source**: the "beaded/dotted stroke" the zoomed proofs caught was
  AA breaking a 1.8-px hairline into beads - the stroke floor is 2.1 px now, continuous at the
  smallest game digits and still half of the old fat stroke. The "112" fuses: the 1's advance
  widened. The strikethrough no longer collides with the digits' waists - it sits below as the
  sheet draws it. The crit ring stands away from the glyphs.
- **Khrone's update, re-verified**: this build is on his 1.0.2.7 tip, zero commits behind - his
  1.0.2.5 per-frame performance work and all his fixes are in (checked against his repo again
  this session, not assumed from last time).

## Español

"Todavía necesita pulido... los números siguen sintiéndose inexactos... las texturas siguen mal" -
escuchado en los tres puntos, y respondido con investigación y medida, no con conjeturas.

- **La fórmula de daño, investigada y respetada**: el pipeline medido de MH4U es ataque real x
  FILO x valor de movimiento x carga x crítico(1.25/0.75) x defensa x zona (multiplicadores de
  filo: rojo .50, naranja .75, amarillo 1.00, verde 1.05, azul 1.20, blanco 1.32, morado 1.45).
  El VALOR nunca fue el problema - se lee de los contadores de daño del propio juego - pero el
  TAMAÑO ignoraba la variable más grande que controla el jugador: el filo.
- **Nuestro propio algoritmo de filo**: ninguna dirección del juego guarda el color del filo, así
  que el nivel se DERIVA de las rachas de daño que ya leemos - el filo es el multiplicador SOBRE
  tus golpes. Tres golpes honestos antes de decir un nivel; antes de eso, silencio.
- **"Pequeño o grande según el daño Y el filo" - hecho**: el tamaño es la escala de daño POR la
  banda del filo: los números de un filo morado leen ~1.4x los de uno rojo al mismo daño. Un
  resplandor fino en el color del indicador susurra el nivel bajo los dígitos.
- **La textura, arreglada de raíz**: el trazo "de puntitos" era el AA rompiendo una línea de 1.8 px
  - el suelo ahora es 2.1 px, continuo en los dígitos más pequeños. Los "112" ya no se fusionan.
  La línea de tachado ya no choca con los dígitos. El anillo del crítico se aleja de los glifos.
- **La actualización de Khrone, reverificada**: esta build está en su 1.0.2.7, cero commits
  atrás.

## 1.3.12-g100

"The damage numbers are huge and inaccurate" - owned. 1.3.11 set their size from the reference
sheet's own pixels, but the sheet is a STYLE sheet drawn large on black: it says nothing about
the HUD's size. On the phone the numbers stood at 70-112 px before the damage scale, up to
210 px with it. **1.3.12 restores exactly the size ladder you had accepted in 1.3.8** - the
game's own units: Small 5.5, Medium 7, Large 9 of the 240-unit screen (16 / 20 / 26 px on your
window, scaled 0.9-1.9 by the hit's damage, so a poke reads small and a Wyvern's Fire reads
big). The sheet keeps governing the STYLE: the hairline strokes, the marks, the colours.

- **The stroke at game size**: the sheet's 1/24 ratio is drawn on 157-px digits and cannot
  survive on 16-26-px ones (that ratio at 20 px is 0.77 px - sub-pixel mush, the "broken
  texture"). The floor now carries: 1.8 px on small digits, 2.8 px on a crit - half of 1.3.10's
  fat stroke, never a ghost, verified clean and legible in the render.
- **Khrone's update is already in**: this fork is built on his 1.0.2.7 tip (published today),
  0 commits behind upstream - his 1.0.2.5 performance work (the game's vertices and the pull
  draws' lists copied once and reused, less work for the phone in every frame), 1.0.2.6 and the
  1.0.2.7 bug fixes are all in this build. Nothing of his was missing.
- **Performance on top of his**: our own damage-number code was the only per-frame cost our fork
  added beyond upstream, and it allocated every frame (two vectors rebuilt per draw). Both are
  reused buffers now - a steady frame allocates nothing in the numbers' path.
- **Accuracy at size**: the marks (brackets, crit lines, shield, burst, arcs, reticle) all scale
  with the digit, so they hug the number again instead of floating around 200-px digits.

## Español

"Los números son enormes e inexactos" - reconocido. La 1.3.11 tomó el tamaño de los píxeles de
la hoja de referencia, pero la hoja es una lámina de ESTILO dibujada grande sobre negro: no dice
nada del tamaño del HUD. **La 1.3.12 restaura la escala exacta que aceptaste en la 1.3.8** -
las unidades del propio juego: Pequeño 5.5, Mediano 7, Grande 9 de la pantalla de 240 unidades
(16 / 20 / 26 px en tu ventana, escalado 0.9-1.9 por el daño del golpe). La hoja sigue mandando
en el ESTILO: trazos finos, marcas y colores.

- **El trazo al tamaño real**: la proporción 1/24 de la hoja está dibujada en dígitos de 157 px
  y no sobrevive en unos de 16-26 px (0.77 px - fango subpíxel, la "textura rota"). Ahora el
  mínimo manda: 1.8 px en dígitos pequeños, 2.8 px en un crítico.
- **La actualización de Khrone ya está dentro**: este fork se construye sobre su 1.0.2.7
  (publicado hoy), 0 commits por detrás - su trabajo de rendimiento de la 1.0.2.5, la 1.0.2.6 y
  los arreglos de la 1.0.2.7 están todos en esta build.
- **Rendimiento además del suyo**: nuestro código de números era el único coste por fotograma
  que el fork añadía, y asignaba memoria en cada frame (dos vectores). Ahora son buffers
  reutilizados - un fotograma estable no asigna nada.
- **Precisión al tamaño**: las marcas escalan con el dígito y vuelven a abrazar el número.

## 1.3.10-g100

Your words, one by one.

- **"It disappears almost instantly"** - the numbers lived 0.7 s
  and spent the last 30 % of that snapping out of sight. A number
  now lives **1.1 seconds** and holds full ink to 80 % of its
  life: what leaves is a drift you can watch, not a cut. Zeros:
  0.5 s, still the quiet fade they are meant to be.
- **"The numbers aren't satisfying"** - the pop was quick but
  small. A hit now lands with weight: the number swells from
  half size to **1.28x** (a crit to **1.45x**) and settles on a
  slow tail, and the number floats higher off the hit while it
  lives.
- **"Texture still not good"** - the dark halo around each
  hairline was a 45 %-black whisper. It is now a real ring at
  70 % black, a touch wider: every digit keeps its edge over
  bright snow and lava, and the colour stroke still owns its
  centre.
- **"Accuracy issues with the numbers"** - the crit test needed
  a part's third hit before it could say anything, so early-fight
  affinity rolls read plain white. A crit on a part's **second
  hit now reads** (the window's own min/max, margins that stay
  honest for shelling's flat runs). Two new test assertions pin
  it: **16/16 green** in the booking test.
- **Multiplayer, hub and room: every layer tested, all green.**
  A hub server that speaks the exact protocol answered our real
  client code 4/4 (list, version gate, silence, garbage); a real
  room hosted in-process took **two real clients** end to end -
  both member lists converge, the game's Wi-Fi frames flow
  between them, chat arrives, leaves are clean (11/11). The
  default hub server is **alive right now** (4 MH4U hubs listed,
  players on them) and the community lobby lists **49 MH4U
  rooms**. Your log is from 1.3.6: every network fix of 1.3.8,
  1.3.9 and the original dev's 1.0.2.7 is in this build - install
  it and Multiplayer > Join a hub lists what is really open.

## 1.3.10-g100

Tus palabras, una por una.

- **"Desaparece casi al instante"** - los números vivían 0.7 s y
  se iban de golpe en el último 30 %. Ahora viven **1.1 s** con
  tinta plena hasta el 80 % de su vida: se van flotando, no de
  golpe. Los ceros: 0.5 s, aún callados.
- **"Los números no satisfacen"** - el pop era rápido pero
  chico. Ahora el golpe aterriza con peso: del medio tamaño a
  **1.28x** (un crítico a **1.45x**) y se asienta con una cola
  lenta, y el número flota más alto del golpe mientras vive.
- **"La textura sigue mal"** - el halo oscuro era un susurro al
  45 %. Ahora es un anillo real al 70 % de negro, un poco más
  ancho: cada dígito conserva su borde sobre nieve y lava.
- **"Problemas de precisión"** - el crítico necesitaba el tercer
  golpe de una parte antes de poder decir algo; ahora un crítico
  en el **segundo golpe ya se lee** (márgenes honestos para las
  salvas planas). Dos afirmaciones nuevas lo fijan: **16/16** en
  el test de anotación.
- **Multijugador, hub y sala: cada capa probada, todo verde.**
  Un servidor de hubs que habla el protocolo exacto respondió a
  nuestro cliente real 4/4; una sala real alojada tomó **dos
  clientes reales** de punta a punta (listas convergen, los
  frames Wi-Fi del juego fluyen, el chat llega: 11/11). El
  servidor de hubs está **vivo ahora** (4 hubs de MH4U) y el lobby
  lista **49 salas de MH4U**. Tu log es de la 1.3.6: todos los
  arreglos de red de las 1.3.8, 1.3.9 y el 1.0.2.7 del
  desarrollador original están en este build - instálalo y
  Multijugador > Unirse a un hub lista lo que hay abierto.

## 1.3.9-g100

Two things you asked for, both done.

- **The original dev's 1.0.2.7 merged in.** All of it: the
  online small-monster crash fix, the hidden touch screen's
  frames drawn (the choppiness in single-screen), the FPS
  counter's "shown" count, the Adreno 618/610 3x floor, the
  PowerVR and Maleoon fixes, hubs over mobile data, the
  pipeline cache kept per driver, PC on Proton/Wine - the
  whole of their release, on top of ours. **No rebuild
  needed: the code library is unchanged.**
- **The damage numbers' texture bugs found by finally
  READING the digits as pixels.** A new audit strokes every
  digit through ImGui's own path and checks the ink, the
  bounding box and the hole topology of each. It caught two
  real shape bugs 1.3.6 shipped: the **1 leaned bare** (a
  flag and a stem with the whole left column empty - "10"
  read lopsided; now a centred stem with its flag), and the
  **4's crossbar met its diagonal**, so the pocket between
  them closed and filled - the wedge under the bar read as
  garbage; the tip now stops short and the pocket stays
  open. All ten digits pass; the audit ships in the repo
  (scripts/audit_digits_139.cpp + the log).
- **The proofs are machine-read now, not eyeballed.** The
  12-type sheet at your window (1594x700) asserts every
  cell: right place, right colour family (white/gold/coral/
  grey/amber/ice), ink present, digit heights healthy -
  12/12 PASS. The booking's 14 assertions still pass on the
  merged tree.

## 1.3.9-g100

Dos cosas que pediste, ambas hechas.

- **El 1.0.2.7 del desarrollador original, fusionado.**
  Todo: el arreglo del crash en línea con monstruos chicos,
  los cuadros de la pantalla táctil oculta (el tirón en
  pantalla única), el contador de FPS con los cuadros
  mostrados, el suelo 3x para Adreno 618/610, los arreglos
  de PowerVR y Maleoon, hubs por datos móviles, la caché
  de pipelines por driver, PC en Proton/Wine - todo su
  release sobre el nuestro. **No hay que reconstruir: la
  librería de código no cambia.**
- **Los bugs de textura de los números, encontrados al fin
  LEYENDO los dígitos como píxeles.** Una auditoría nueva
  traza cada dígito por el propio camino de ImGui y revisa
  la tinta, la caja y la topología de agujeros de cada uno.
  Encontró dos bugs reales del 1.3.6: el **1 se inclinaba
  pelado** (bandera y tallo, toda la columna izquierda
  vacía - un "10" leía chueco; ahora un tallo centrado con
  su bandera), y la **barra del 4 tocaba su diagonal**, así
  el bolsón entre ellas se cerraba y se llenaba - la cuña
  bajo la barra leía como basura; la punta ahora se queda
  corta y el bolsón queda abierto. Los diez dígitos pasan;
  la auditoría va en el repo.
- **Las pruebas ahora las lee la máquina, no el ojo.** La
  hoja de 12 tipos en tu ventana (1594x700) afirma cada
  celda: lugar correcto, familia de color correcta, tinta
  presente, alturas sanas - 12/12 PASS. Las 14 afirmaciones
  de la anotación siguen pasando en el árbol fusionado.

## 1.3.8-g100

You called the last build's proofs a show, and you were right: the
proofs drew hand-seeded kinds and never ran the classifier that
decides them. This build is the answer.

- **The real bug, found by testing the booking for the first time.**
  The part tracker held each hit's place as a WORLD-space offset from
  the monster's centre - and a monster's turn reshapes that offset,
  so in real combat the "same part" test reset on almost every hit,
  a part never settled, and every number read plain white: no crit,
  no gold, and the marks only draw for kinds that never fired. "I
  don't see the format or visual at all" was literally true.
- **Rebuilt on the game's own data.** The damage counters are the
  game's own per-REGION booking of every hit, and the counter's index
  is the part's identity - it cannot move when the monster does.
  Baselines are per region now and settle fast (half-weight over a
  part's first five hits); the flat-run window reads the last four
  hits, so a farmed part no longer drifts into "shelling".
- **The crit is the game's own math:** +25% / -25% of the part's
  baseline - the measured affinity roll (Capcom's manual and the
  community's data agree). The roll itself is not in readable memory;
  the size against the part's own run is the honest read, and the
  trace says which.
- **Sizes: your point taken - "it's in-game".** A digit is now N
  units of the game's own 240-unit screen (N/240 of the picture's
  height), scaled 0.9-1.9 by the hit's own damage: the number travels
  with the game's picture, whatever the window.
- **The research you asked for, done properly.** Raw = attack / class
  divider x motion value x sharpness x hitzone x quest defence; every
  reference models per-hit damage as an integer (floored, minimum 1) -
  the numbers show the game's own booked integers and are never
  recomputed. Fixed damage (shells, bombs) ignores hitzones - the
  flat-run red. Monster HP does not scale with player count in 4U.
  Sources: Capcom's MH4U web manual, kiranico.com's MH4U game data,
  the YADC and Calculating Palico calculators, fextralife's affinity
  and weapon-mechanics pages.
- **The first test that runs the real thing.**
  mh4n/port/tests/test_hunt_aids_booking.cpp drives the actual booking
  code over a synthetic console - a monster that TURNS between every
  hit - and asserts gold-on-the-third-hit, the +/-25% crit
  marks, shelling red, the per-region split, the size ladder and
  the quest-end report (the poison scenario asserts its drop is
  booked; its grey kind is 1.2.11's own unchanged gate, which this
  harness's first-read swallow cannot exercise honestly). The
  proof log ships with the release.
- **The quest's end now reports what it booked** ("the quest's
  numbers: ..."), so the next "colours do not work" report is answered
  from the log alone.

## 1.3.8-g100

Dijiste que las pruebas del build anterior eran un show, y tenías
razón: dibujaban tipos sembrados a mano y nunca corrían el
clasificador que los decide. Este build es la respuesta.

- **El bug real, encontrado al probar la anotación por primera
  vez.** El rastreador de partes guardaba el lugar de cada golpe
  como un desplazamiento en ejes del MUNDO desde el centro del
  monstruo - y un giro del monstruo cambia ese desplazamiento, así
  que en combate la prueba de "misma parte" se reiniciaba en casi
  cada golpe, una parte nunca se asentaba y todo número salía
  blanco: sin críticos, sin dorado, y las marcas solo se dibujan
  para tipos que nunca se dispararon. "No veo el formato ni lo
  visual" era literalmente cierto.
- **Reconstruido sobre los datos del propio juego.** Los contadores
  de daño son la anotación del juego POR REGIÓN de cada golpe, y el
  índice del contador es la identidad de la parte - no se mueve
  cuando el monstruo lo hace. Las líneas base son por región y se
  asientan rápido; la ventana de "racha plana" lee los últimos
  cuatro golpes.
- **El crítico es la matemática del juego:** +/-25% de la línea base
  de la parte - el roll de afinidad medido (el manual de Capcom y
  los datos de la comunidad coinciden). El roll no está en memoria
  legible; el tamaño contra la propia racha de la parte es la
  lectura honesta.
- **Tamaños: tu punto aceptado - "es in-game".** Un dígito es ahora
  N unidades de la pantalla de 240 unidades del juego (N/240 de la
  altura de la imagen), escalado 0.9-1.9 por el daño del golpe.
- **La investigación que pediste, hecha en serio.** Los números
  muestran los enteros que el propio juego anota (nunca
  recalculados); el daño fijo (balas, bombas) ignora las zonas de
  golpe; la vida del monstruo NO escala con los jugadores en 4U.
  Fuentes: el manual web de Capcom, kiranico.com, las calculadoras
  YADC y Calculating Palico, fextralife.
- **La primera prueba que corre lo real.**
  mh4n/port/tests/test_hunt_aids_booking.cpp maneja el código real
  de anotación sobre una consola sintética - un monstruo que GIRA
  entre cada golpe - y afirma el dorado al tercer golpe, las marcas
  de crítico +/-25%, la bala en rojo, la división por región, la
  escalera de tamaños y el reporte del fin de cacería (el escenario
  de veneno afirma que su caída se anota; su color gris es el
  código propio de 1.2.11, sin cambios).
- **El fin de la cacería ahora reporta lo que anotó**, y el próximo
  reporte se responde desde el log solo.

## 1.3.7-g100

You said "failed again", and your log named every failure. Five
complaints, five causes found in the log and the 1.3.6 code - all five
fixed, and the proofs re-rendered at your phone's REAL geometry this
time, not the one I had assumed.

- **"Too big" - measured, owned.** Your log's window line says
  1594x700 with single_screen on: the top rect IS the whole window,
  30% taller than the 540-px shape I calibrated 1.3.6 against. My
  "Medium" was landing at 33.6 px on your glass. The ladder is
  recalibrated for your real window: Small 14 / Medium 18 / Large 23 px
  of base digit height - and the size row still picks it.
- **"All of the numbers are fixed size" - you caught a regression.**
  1.3.6 quietly DROPPED the damage scale that 1.1.5-1.3.5 had, so every
  number drew at one size. It is back, multiplied into the base: the
  booking's own absolute ladder (0.9 at 4 damage, 0.95 at 25, 1.27 at
  100, 1.62 at 400, 1.9 at the top) - a poke reads small, a Wyvern's
  Fire reads tall. The proof render shows 4 / 25 / 100 / 400 at 11 to
  33 px in one row.
- **"The numbers are mismatched" - two causes, both mine.** First,
  1.3.6's "stack" rule TELEPORTED a number up to four digit-cells up
  the instant it was born, so a hit's number appeared far from where
  the hit landed. The teleport is gone: a number stays at its own
  hit. Second, mh4sd had zero jitter, so a run of hits on one spot
  drew digit over digit. Runs now spread a little by their id, as the
  classic styles always did.
- **"The colors are broken" - the halo was eating them.** The 1.3.6
  halo was stroke+1.2 px at 65% black - a fat dark smudge around a
  2-px colour stroke: on your phone's bright scenes a gold digit read
  grey. The halo is now a true 1-px ring at 45% black, the body
  stroke carries more ink than the ring around it, and a RESISTANT
  part (the booking's kHitHard) finally gets its own cool dim white
  instead of sharing the plain hit's white - the two words read as
  two.
- **"Animations does not work" - they did, but you couldn't see
  them.** The 1.3.6 pop (0.70 -> 1.12 over 160 ms) was too small and
  too slow to read at 60 fps on a phone. Now 0.55 -> 1.18 in 110 ms
  (a crit to 1.32), and the marks open front-loaded - measured in the
  proof: 239 to 363 ink pixels between two consecutive frames.
- **"The accuracy is off" - what the log says, honestly.** The
  numbers are the game's own booking of each hit (never recomputed),
  and your log shows the booking reading the right version (USA
  v1.3.0, the reference - "0 of the port's addresses" in that version
  is the NORMAL line, not an error). But the COLOURS classify each
  hit by baselines that warm up over three hits - on a fresh monster
  the first hits read "normal white" until the part's own run exists,
  and a crit marks a hit 20% over the PART's baseline, not the game's
  own affinity roll (the game does not expose it). If a number's
  VALUE ever looks wrong, turn on `hunt_trace` in mh4u.ini: it logs
  every booking line (value, kind, crit, place, age) and the next
  report can name the exact hit.
- **Also in your log, not a bug:** the "hook not a function" warnings
  in the older 7z log are from a 1.2.x session with a different code
  mod loaded - not this build. And the video is from before 1.3.6
  existed; it shows the old solid-font numbers.

## 1.3.6-g100

You sent the reference sheet and the blueprint, and the look is now
YOURS, not a generic font's: hairline wireframe digits drawn as vectors,
your sheet's twelve marks, every one of them animated, and the size back
under your hand.

- **Why it looked generic, owned.** The digits were the solid menu font
  with a colour swap - "any difference between ordinary damage numbers
  and this garbage" was exactly right. Your reference sheet's digits are
  hairline wireframe strokes, pure outlines. The font is gone entirely:
  every digit 0-9 is a vector polyline, stroked crisp at any size, with
  your sheet's own 1-px dark halo (65% black) so the hairlines read over
  bright snow and lava. No font atlas is involved anywhere, so the whole
  1.3.1-1.3.3 glyph-texture bug class is dead by construction.
- **Your sheet's colours, sampled from your JPG** - not approximated:
  white `#F3F3F3` (a hard/resist part), gold `#F4D04C` (a weak spot,
  your hitzone >= 45 word), coral `#EC7954` with corner brackets (a
  broken part), red line `#C3484B` with a diamond spark (a positive
  critical), blue line `#4882C3` with a centre notch (a negative
  affinity), grey `#92979E` struck through (a zero, and the deflection
  mark), amber `#F19135` with a shell burst (fixed damage: shells,
  Wyvern's Fire, bombs), ice-blue `#8FC3EE` with a shield (an Apex wall
  / Elder barrier), the cyan `#76C2CD` double outline (Dragonblight),
  purple `#B4A6E0` side arcs (a Wystone suppressing Frenzy), the cyan
  chevron (an aerial hit building mount), and the gold crosshair ring
  (a shot inside critical distance).
- **Every mark MOVES** - your words: "don't just slap a png and call it
  a day". The crit line draws itself left to right with the spark
  flashing at its centre as it arrives; the negative line draws with its
  notch dipping in; the strike-through wipes through; the brackets
  slide from the number's centre out to its corners; the shell burst's
  eight rays fly out and settle; the shield pops in and breathes; the
  blight ring breathes around the digits; the arcs glow in and out; the
  chevron drops in with a bounce; the crosshair ring shrinks onto the
  number and locks, ticks at the cardinals. All on the hit's own clock,
  never a frame count, so they hold at any FPS.
- **What fires today, and what waits - honest.** Live from the game's
  own booking: the weak/hard part words (gold/white), fixed damage
  (amber + burst), the positive/negative critical rolls (red line +
  spark / blue line + notch), and the zero (grey, struck through). The
  five state marks - broken part, Apex shield, Dragonblight double
  outline, Wystone arcs, aerial chevron, gunner critical distance - are
  drawn and wired to a flags field, but NO reader sets them yet: the
  game's memory does not expose those states at any address this port
  knows. The day one is read, its mark lights; none will lie to you
  until then.
- **Sizes: the ladder came down and the row came back.** 1.3.5's Medium
  was the classic styles' 7.5% - a solid-font size - and on a wireframe
  digit it read "why so big". The new ladder is Small 18 px, Medium
  26 px, Large 33 px on your 540-px glass (3.4/4.8/6.2% of the screen):
  your own 1.3.4 spec's 24-27 px at 1080p, scaled honestly. And the
  Damage-number-size row is back in the menu with mh4sd chosen - you
  pick the size, not the mod. (The colour row stays hidden: the hit's
  own kind colours each number.)
- **Seen before shipped.** The harness now renders an ANIMATED proof:
  the real ImGui, the real draw code, your exact 1332x540 geometry, the
  twelve types spawning in sequence at a true 30 fps timeline - the GIF
  and the 12-type grid sheet are attached to the release. The digits
  were machine-read off the render and verified value-exact
  (26/84/112/95/41/62/50/34/78/90/45/105); the double outline's
  stroke-gap-ring was verified against your own sheet's pixel
  structure. Two capture bugs were caught and fixed on the way (a
  wall-clock timeline that let the numbers die of old age mid-GIF, and
  a pass-ladder leak that briefly erased 3/4 of the grid's ink) - both
  found by pixel-counting the output, both owned here.

## 1.3.5-g100

1.3.4's numbers were half the size they should have been. Measured,
owned, fixed - and this time the fix was SEEN before it shipped.

- **What broke, in plain words.** Your "24-27 px at 1080p" spec was
  divided by 1080 and then scaled by the top screen's height - which is
  540 px on your phone, not 1080. The result: digits **10 px tall** on
  your glass, the crit star **6x4 px**, the accent bar a smear. "Super
  tiny", "where's the graphics" - exactly right. Everything else was
  drawing, but at a size the eye cannot read, which also made the pop
  and rise look like nothing at all.
- **How I know.** I built a renderer harness that compiles the real
  ImGui with the real draw code, fabricates the eight hit states at
  set ages, and rasterizes the frames to images - your screen's exact
  geometry (1332x540). The 1.3.4 code rendered 16x10 numbers. No more
  shipping render code without looking at the render.
- **The fix.** The size ladder is now fractions of the top screen's
  height, the honest constant: Small 4.8%, Medium 7.5%, Large 9.8% -
  which puts Medium back at the exact size you were happy with in
  1.3.2 (40 px on your glass; your "59 px a bit big" was this same
  7.5% on a taller screen). Rendered: digits **35 px tall**, star
  **17 px with its rays**, pop **41 -> 35 -> 33 px** across its
  160 ms beat, crit clearly bigger than normal at the swell, zero
  resting small with no bounce, the fade a proper curve. The outline
  scales with the number (4-5 px at these sizes) instead of the
  fixed 2-px hairline that vanished next to a bigger digit.
- **Everything from 1.3.4's rewrite holds**: digits through ImGui's own
  AddText at one size per number (no atlas re-bakes mid-animation, no
  hand-rolled texture path), the pop a scale on the vertices that call
  just wrote, the marks, colours and kinds by your spec.
- **The proof sheet** (before/after, same hits, same screen) is
  attached to the release: proof_1.3.5.png.

## 1.3.4-g100

1.3.3's numbers, broken by its own rewrite - found, owned, fixed.

- **What broke, in plain words.** 1.3.3 replaced ImGui's text
  drawing with its own hand-written glyph quads, and that path had two
  bugs. It never bound the font's texture, so the digits sampled the
  wrong one - what reached the screen was bars of flat colour, not
  numbers ("only colors", "the numbers don't work"), with only the
  marks (the crit star, the accent bars) drawing as they should. And
  its drawing pen started at the number's CENTRE instead of its
  top-left, so every number hung half a run right and half a line low
  of the hit ("inaccuracy", "the damage is shallow" - a number sitting
  below where the hit landed reads as the wrong hit). Both were mine.
- **The fix, and what it keeps.** The digits now draw through ImGui's
  own AddText - the exact path the menus take, whose texture binding
  and glyph placement are proven on this device - at ONE whole-pixel
  size for a number's whole life. The pop is a scale applied to the
  vertices that call just wrote, about the number's centre, so the
  font never asks the atlas for a new size mid-animation (1.3.1-1.3.2's
  per-frame re-bakes - what physically broke the numbers in long
  combos - stay gone). The outline is eight AddText copies at a FIXED
  2-px ring (the spec's own 2 px at the 1080p reference): at 2 px they
  cannot smear, and 1.3.2's 11%-of-size mush - the "broken png" ring -
  stays gone too.
- **The animations, back and readable.** Normal 0.70 → 1.12 → 1.0 over
  0.16 s, a crit 0.65 → 1.25 → 1.05 → 1.0 over 0.20 s (the 1.05 holds a
  beat - the crit's own fourth keyframe), a weak point 0.75 → 1.12 →
  1.0, a zero 0.85 → 0.95 resting small with no bounce. All cubic
  ease-out on the clock, never the frame count. The rise is the spec's
  24-30 px at 1080p over the number's life; the fade holds full to 70%
  then leaves sharp (a zero fades its whole 400 ms).
- **The sizes, now the spec's own.** 24-27 px at the 1080p reference
  (26 px at Medium, scaled by the screen's height / 1080; Small 0.8x,
  Large 1.3x) - half of what the old "wilds" sizes were, per your
  "24-27px at 1080p reference resolution".
- **The marks, kept.** A crit keeps the number's own colour and puts
  the pink #FF72C5 star above it; a negative affinity keeps the colour
  and puts the blue accent under it. Weak points stay orange #FF9A38
  with a 1-px brighter rim, fixed damage purple, the game's own steps
  blue, zero grey #9299A4 - the body's colour is what the hit was,
  never the element.
- **The performance question, answered from your own log.** The run
  you sent shows 43.9 → 51.9 → 54.5 → 57.8 FPS across the hunt - the
  same profile as 1.3.2's log from the same heavy first area (42.7 →
  46.1 → 50.7). The first minute is the area loading, not the numbers;
  game and render each stayed under 0.65 of a core. If a hunt ever
  reads slower with the numbers ON, turn on Settings > Advanced >
  hunt trace and send the log again: it will say which of the two it
  is.

## 1.3.3-g100

The numbers rebuilt to your spec, the option renamed, the bloom turned down.

- **The broken look - found and fixed at the root.** Two bugs were stacking
  on every number. First, the outline was drawn as EIGHT copies of the whole
  number at offsets of ~11% of its size - at 40 px that is a 4-px smear of
  eight half-blended copies, which is exactly what reads as "a broken png
  number". Second, and worse: the pop animation changed the FONT SIZE every
  frame (1.6x down to 1.0x walks through ~30 sizes per number), and every new
  size bakes a fresh glyph atlas page and updates the atlas texture - mid
  combat, dozens of numbers, hundreds of atlas rebuilds a second. That churn
  is what "physically breaks" the numbers under a long combo. Now: every
  number is laid out at ONE whole-pixel size, the pop is a scale on the
  glyph quads themselves (drawn by hand, ImGui's own render loop's math),
  and the outline is ONE scaled copy - a true uniform 2-px ring that follows
  the glyph's real shape. Nothing re-bakes; nothing smears.
- **The spec's colours and marks.** Normal: warm white #F5F2EC. A weak
  point: orange #FF9A38 with a brighter edge. Fixed damage (shells, Wyvern's
  Fire, bombs): purple. The game's own step (poison, blast): blue. Zero
  damage: grey #9299A4, its own quiet 400 ms life with no bounce. A positive
  crit keeps the number's own colour and puts a small pink #FF72C5 star
  above it; a negative affinity keeps the colour and puts a blue accent
  under it. The mark is the roll; the body's colour is what the hit was.
  No element colour exists: the game books each hit as one combined number,
  and nothing here invents a split.
- **The spec's motion, all time-based (never frame-counted).** Normal pops
  0.70 → 1.12 → 1.0 over ~0.13 s and floats up 24-30 px over ~0.7 s. A crit
  0.65 → 1.25 → 1.05 → 1.0. A weak point 0.75 → 1.12 → 1.0. A zero just
  0.85 → 0.95 and fades within 400 ms. All cubic ease-out, all restrained:
  no jitter, no rotation, no oversized text.
- **The accuracy, plain.** The value shown is the game's own booking of the
  hit, taken from its per-region frame counters - never recomputed, never
  invented, never clamped on its way to the screen. A miss shows nothing (a
  null sign is never drawn for a plain miss); a genuine zero is its own grey
  state; the classification (weak part, fixed, the game's step) rides as
  flags on the game's own value.
- **Renamed: MH4U system damage (mh4sd).** Your words: "forget my wilds,
  rename the option to mh4u system damage, mh4sd for short". It never was
  another game's system - it reads MH4U's own damage - so it carries its own
  name now. A saved "wilds" setting is read as mh4sd; nothing breaks.
- **Bloom down to 40%.** Your "the bloom is too high, just tune it down to
  40%": the glow's strength is now 40% of what 1.3.2 shipped (0.072 from
  0.18), the knee stays where you asked it (40% below the engine's).

## 1.3.2-g100

Four things, each from your words.

- **The calculation - fixed at the counter's root.** The game books each
  frame's hits in per-region counters and CLEARS them when the frame is done;
  1.2.12 read them as a running total (a diff against the last frame), which
  is only right while the previous frame was zero. Two hits on the same part
  in consecutive frames - Wyvern's Fire's four blasts, a lance's pokes, a
  dual blade's spam - showed the DIFFERENCE between bookings, or nothing when
  two equal hits cancelled. That was your "calculation is a bit off". The
  read now runs per GAME frame (the game's own frame counter owns it, so
  frame generation never double-shows a hit) and takes the fresh values; the
  health cross-check stays as the arbiter, so nothing can invent a number.
- **The numbers - more reactive.** The pop is bigger and quicker: 1.6x over
  0.10 s with a cubic ease-out (was 1.45x over 0.12 s, quadratic) - most of
  the motion lands inside the first 40 ms, which is what reads as snap. The
  fade holds full longer then leaves sharp (squared tail from 78% of its
  life), and the crit brackets close in the same beat (0.12 s, was 0.15).
  Rise, stack and size ladder unchanged.
- **Bloom - the threshold 40% lower, our own glow.** The engine's bright-pass
  knee lives inside the game's own draw at addresses this project does not
  guess, so the glow is the app's own, drawn in the same pass as the screens'
  final present (no extra pass, nine taps a fragment): a 3x3 ring of
  neighbours, each soft-thresholded at a knee 40% BELOW the engine's own,
  added back gently. The mid brights - a weapon's edge, a torch-lit wall -
  now glow where the engine's knee left them dark. It rides the game's Bloom
  row: on with it, off without it, live in the settings menu.
- **Colour grade - one HD grade, nothing that shifts colour.** Your word on
  the old list: "it is just extra colors we don't want that, we want a more
  hd look". ACES bleached saturation, Vibrant/Punch pumped chroma, Realism
  paled the dyes, HDR lifted exposure - all gone. HD is a luma-only S-curve
  (a modern panel's contrast) with the colour carried round the new luma, so
  no hue, no saturation, no white point ever moves. Old saved grades map to
  HD, so nothing breaks. NOTE: your [Colour] rows (Saturation 16, Contrast
  14) also shift colour - for the plain HD look, set them to 0 in Graphics &
  Audio > Colour.

## 1.3.1-g100

Your spec, drawn exactly as you wrote it - and the PNGs are gone.

- **The look, rebuilt to your spec.** The sprite atlas (the PNG digits and
  their marks) is retired whole: the numbers draw in the app's own scalable
  font, sharp at every size, and nothing is drawn over them but what you asked
  for. The colours are your words, one for each kind of damage: **Physical -
  the default game white. Fixed - purple. Proc - blue** (poison, blast, the
  mount's finish). No element red, and here is the honest reason: the game
  books every hit into its per-region counters as ONE combined number - raw +
  element together, the same single number every MH4U damage-number mod reads
  from the same place. An element split exists only inside the hit calculation
  itself, at a hook address this project does not know and will not guess
  (1.2.9/1.2.10: a guessed address was the crash loop). When a split is
  provable, red arrives; until then no fake red is shown.
- **The crit marks, your design**: "use [ ] when red pops up two [0] close up
  highlights etc" - on a positive crit, two GOLD brackets close in around the
  number over 0.15 s (cubic ease-out, fast in and gliding home, no overshoot);
  on a negative crit an amber-red minus line slides in under the number. The
  mark is the roll and nothing else - no star, no null sign, no spike. The
  pop, rise, fade and stack stay as they were.
- **The full uncapped damage - confirmed from your log's session.** The exact
  path reads the game's own per-region booking: your endgame slam on a 71-hp
  Jaggi shows the slam's real number, not the health the Jaggi had left. The
  ceiling (booked <= 4x the drop, with the first half explained) was verified
  line by line this round; nothing clamps the value anywhere on the way to the
  screen.
- **The lag - your log, this session, read in full.** The game made 42.7, then
  46.1, then 50.7 FPS of its own at 3x resolution. The game and render threads
  each used under 0.6 of a core - the CPU is not the wall; the GPU is, painting
  3x-wide pictures with shadows and bloom. FrameGen gave up exactly as
  designed and STAYED off - it can only double what the game can really make.
  No app change conjures GPU time: the lever that exists is the 3D resolution
  row (100% -> 66% or 50%). At 66% the game should hold 60 of its own, and
  FrameGen re-engages on its own (it needs the game at half the display's
  rate). The numbers are yours, not mine.

## 1.3.0-g100

The colours are back, and this one is my fault, said plainly. Plus: every log now
answers the questions a report asks.

- **The colours and the crit's star, fixed at the root.** 1.2.12 gave the numbers
  their exact values and, doing it, broke what coloured them: the exact path I
  added forced every counter-explained number to plain white or grey and skipped
  the whole classification - the part's word (gold a soft part, grey a hard one),
  the flat-run test (red, a shelling), the crit's star, the size ladder. Since most
  hits are counter-explained, nearly every number on the screen went white: "the
  colours/animation does not work", exactly. This build runs the FULL
  classification on every exact number, the same code the health-delta path runs:
  the part baselines are fed by the exact values (a head combo builds the head's
  baseline and shows gold on every hit, as in Wilds), a flat run still says fixed
  damage red, a hit over the part's own baseline still carries the star, and the
  size ladder works again. The pop, the rise, the fade and the stack were never
  gone - they were all there in 1.2.12, waiting for kinds that never came.
- **The bloom: the code is verified, and the log will now say.** The engine's
  bloom path is unchanged since 1.2.8 (the game's own chain, drawn at the internal
  scale; the row in the app's settings is live). What was missing is proof of what
  actually runs on YOUR phone: from this build, the log says once per session
  whether the engine's bloom drew or was off ("the engine's bloom drew this
  session" / "is off: it never drew"). If it still reads wrong after this build,
  send log.txt and the line is already there - no round trip, no guessing.
- **The lag: the fix is in 1.2.12, and it needs testing, not another change.** The
  regression was mine in 1.2.11 (the picture generator forgot its give-up on any
  menu open and re-armed the retry churn); 1.2.12 made the give-up stand for its
  quest. If it still lags on 1.2.12+: the [FrameGen] lines in log.txt name the
  cause - send them. And one thing said plainly: when the generator gives up, the
  game's own pictures run for the rest of that quest. That is the fix working -
  the phone cannot draw the game and the made pictures both at once, and the
  honest answer is to stop trying, not to keep paying for pictures it throws away.

## 1.2.12-g100

The exact hit values, at last - read from the game's own booking of them, no hooks, no library
rebuild. And the frame-rate regression of 1.2.11 is undone.

- **The damage numbers, exact.** The game itself books every hit's damage, per region of the
  monster's body, in counters its damage step fills (the same values the open-source Wilds-style
  mods hand their drawing code from their hooks). This version reads those counters from the walk
  that already reads the monster's health every frame, and shows a number per region that booked
  damage: the game's own value, not the health it had left. That is what was wrong with "26" on a
  one-shot Jaggi: the health-delta path can only ever show the health the game actually removed -
  a 90-health Jaggi dying to a 300-damage hit shows 26 when 26 is all the health it had. The
  counters hold the 300. Overkill now shows as it was dealt; two hits landing in one frame show
  as two numbers (the regions booked them separately); a value the counters cannot explain falls
  back to the health-delta path exactly as before. Every read is value-checked against the
  health drop itself, so a stale or garbage counter can never invent a number.
- **The performance regression, undone.** 1.2.11 made the picture generator forget its
  give-up every time ANY menu opened - the settings, a game menu, a message - so a quest that
  had honestly given up (the phone cannot draw the game and the made pictures both at once)
  re-armed itself mid-quest and the retry churn came back with it. That was "worse now". The
  give-up now stands for the quest it was earned in; only walking back out to the title - a real
  restart - gives the next quest its own fresh chances.
- **The honest limits, still:** the hitzone value itself is not in these counters (the mods read
  it from the hit record at their call sites), so a number's gold/grey stays the part-based word
  it was; the crit star needs the part's own baseline as before. And the bloom: unchanged from
  1.2.11 - the engine's own pass at its own resolution; its frame-rate cost with the picture
  generator is what the give-up fix above governs.

## 1.2.11-g100

The damage numbers tell the truth now, and the bloom stops costing the frame rate it never
needed. **No code library rebuild: install and play.**

- **What the numbers got wrong, and the fix:** the numbers come from the game's health between
  frames (the library carries no per-hit value - that needs hook points whose addresses I will
  not guess at again, after what the last guess cost you). Two things made them feel wrong:
  a drop the game itself takes - a poison tick, blast, the mount's finish - was read as a
  hunter's hit, or worse as fixed damage: a poison tick on a fresh monster showed as a red
  "fixed" number at the monster's middle, and a tick over a wounded leg fed the leg's own
  baseline a number that was never the leg's. That is what made every number look the same
  ("plain, no state, the Wilds style stripped"): the kinds almost never varied, so the Wilds
  colours (gold a soft part, grey a hard one) and the crit's star had almost nothing to show.
  Now the game's own steps are their own kind - grey, wherever they land - and the hunter's
  hits keep their part's word. The colours and the star vary again; the pop-in, the rise, the
  stack and the spike were never gone, they just had nothing to differ on.
- **The bloom and the frame rate:** your log told the whole story. With the engine's bloom on,
  the game holds 41-54 of its 60 - and the made-picture generator kept trying anyway: a 20 s
  pause, a try that slipped again within seconds, another pause, every try re-running its passes
  only to throw the picture away. That churn is what "dropped like a ton" felt like. The second
  slip now gives up for the quest (the first is still a warning with a 20 s pause), and going
  back to the title gives the next quest its own fresh chances. The look of the bloom is
  untouched: it is the game's own pass, as a 3DS drew it.
- **What I could not fix, said plainly:** two hits that land inside one game frame still show as
  one number (the game's health is only read once a frame), and the value is the health the game
  took over that frame, rounded by nothing - it is the game's own math, shown honestly. Per-hit
  exact values need real hook addresses found in this binary first; I will not ship another
  address I have not verified against it.

## 1.2.10-g100

The crash loop fixed at its root, and the builder can never do it again. **No new code library is needed** - the one
your last build made (the two hours) is exactly what this version wants; if the game still complains about the pair,
it heals it by itself now (details below).

- **What broke (and why it kept asking to rebuild):** 1.2.9 added two hook points whose addresses I took from another
  project's Ghidra naming of the game - in THIS binary the whole region around them is one giant function, so they were
  never function starts. The builder warned ("not a function"), dropped them, and translated different code - which
  changed the library id. The app then refused the library the builder itself had just made, asked for a rebuild, and
  the rebuild produced the same mismatch, two hours at a time, forever. Your log had the whole story in it (the
  "40572 functions, 32 hook points" line and the two warnings under it). 1.2.9's exact-damage experiment is out; the
  numbers are back on the 1.2.8 path (values, colours and animations as they were in the game you played today at
  16:18, before the update).
- **The library id is what 1.2.8 wanted again** (`51688f774b3719c6`): the two bad hook points are gone from
  config/hooks.txt, so the tools make the same library they made before 1.2.9. The .so your last build left on the
  phone embeds exactly that id - the game loads it as it is.
- **If the .so and its .id file still disagree** (the state the crash loop left: a .so from one tree, a .id from
  another), the game no longer refuses them: it rewrites the .id file from what the .so says of itself (the .so is
  the truth of what was built), logs it, and goes on.
- **The builder cannot ship a broken pair again:** a hook point that is not a function start is now a fatal error in
  the first minutes of a build (not a warning under two hours of compiling); the builder verifies that the library
  it links really embeds the id the .id file claims, before any of the pair is installed; and the installer checks
  the pair one last time. A bad address now costs minutes, not an evening.

It installs over 1.2.9-g100. Nothing to rebuild: the code library from your last build is the one this version runs.

## 1.2.9-g100

The numbers exact (each hit its own value, straight from the game), frame generation that cannot deadlock off any
more, and one display mode change at the start instead of three.

- **MAKE YOUR CODE LIBRARY AGAIN for this one** (System > Your game > Build code library). Two hook points were
  added to the game's own hit path (config/hooks.txt), and the app starts only with a library made by this
  version's tool. The app tells you so at the game's start; without a new library everything else below still
  works, the damage numbers on their old (health-delta) path.
- **The damage numbers are exact now.** The old way watched the monster's health and did arithmetic: two hits of
  one game frame read as one number of their sum, a poison tick and a hit read the same, and every value was the
  health's difference, not the hit's own. The game's own damage function (monster_hit_damage, 0x00921f74 - the
  same function the m4-mods damage numbers mod hooks on the console) is wrapped now: its own argument carries the
  hit's final damage, the exact number the game dealt, each hit its own number the moment it lands. Status damage
  (poison, blast, the mount's finish - the damage step, 0x00920104) shows in the mod's own grey, at the monster's
  body. The Wilds colours, the pop, the rise, the fade and the stack are all in the app layer and unchanged; what
  changed is the value and the count: what you see is what the game dealt.
- **Frame generation cannot deadlock off any more.** Your log told the whole story: at the title screen the
  verdict said "no pictures" and dropped the panel from 120 to 60 Hz; back in the game the 60 FPS limit no longer
  divided the 60 Hz panel, the "half the refresh rate or less" gate refused every frame (2950 of 2950 in the
  log's last minute), and the vote back up needed pictures being made - which the gate refused. Frame generation
  was off for the whole session. Now the panel is kept at twice the FPS limit whenever the setting is on (a title
  screen, a menu, a load - none of them demotes it), and only the give-up (the third time the game falls behind
  with the pictures made, a phone that truly cannot) takes it back down. The 120/60/120 flapping at every start
  is fixed too: the saved FrameGen state reaches the display picker together with the FPS cap, before the window
  exists, so the panel lands on 120 Hz once, not via 60.
- **The stutter on frame drops**: the pacing of 1.2.7 (whole fractions only, the drops kept as short as the
  frames that made them) is unchanged - with the panel now steady at 120 Hz and the made pictures actually
  flowing (not deadlocked off), a dropped game frame is one 25 ms picture between two made 8 ms ones instead of
  raw judder at 60. Steady frame rate (the switch) still evens a phone that cannot hold its cap at all.

It installs over 1.2.8-g100. The code library change above is the one thing to do by hand.

## 1.2.8-g100

The bloom drawn the way the khorne build draws it, and the Wilds numbers' star where the mod puts it.

- **The bloom: the khorne build's own look, at last.** The player's word was plain - the khorne build's glow
  reads right, ours has not since 1.2.4 - and this fork's history explains it: the 1x narrow-bloom chain
  (the engine's bloom buffers forced to the 3DS's own resolution, their tiles pulled into the scene's image
  by a scaled draw) is this fork's own experiment, two transports of it tried (the blit of 1.2.4, the
  sampling fragment of 1.2.6), and on their phone's Mali neither reads right. The upstream (khorne-hub)
  build draws the engine's chain at the internal scale and its glow reads right. So that is what ships now:
  the narrow chain is OFF by default, the engine's bloom draws exactly as the upstream does it, and the
  experiment stays opt-in (MH4N_NARROW_BLOOM=1 in launch.txt's env=) for a driver that takes it. Nothing
  else in the renderer changed: the same chain, the same cost as 1.2.3 and the khorne build's.
- **The Wilds numbers' star, the mod's own anchor.** Read out of the mod's own source (its damage_numbers.c
  and its curated tuning): the star's centre goes 0.45 digit cells ABOVE the digits' centre - tangent to the
  first digit's top-left corner, clear of the digit's body - with the anchor offset measured on the same
  frame the digits draw in (the pop rides the whole group together, as the mod's layout group scales its
  children). 1.2.6 had the offset's sign flipped: the star's bottom edge sat at the digits' centre line, a
  pink blob over the number instead of a sparkle at its corner. One sign, the whole picture. And the star
  now shows only where the mod shows it: a critical hit of a hunter's (a fixed number - a shell, a bomb -
  has no crit word and draws none).
- The rest of the Wilds numbers was checked against the mod's source and already matched: the 0.7-cell
  advance, the 1.45 pop over 0.12 s, the 16-unit rise, the fade from 70 %, the stack (radius 14 units,
  0.35 s, 1.05 cells a step, four at most), the colours (white a normal hit, gold a weak part, grey a
  bounce), the digit sprites themselves.

It installs over 1.2.7-g100. Your code library stays valid.

## 1.2.7-g100

The crash found and fixed, frame generation actually making pictures on the 120 Hz panels, and the truth about
1.2.6's "broken".

- **The crash, ours, found in the X6882's log and fixed.** Every session died ~3 minutes in: SIGSEGV, pc 0,
  inside the presenter's lateness feedback. The ring of lately-sent buffers is walked once a present; its guard
  held the timestamps function pointer at the loop's top - but the failure path inside the loop nulls that
  pointer (after 8 queries in a row fail, which on that Mali driver is every frame: EGL_BAD_ACCESS, 268 a
  session), and the loop's next entry re-read the global and called it: a call to null. The disassembly of the
  shipped libmain.so showed it exactly (blr x8 at present_pacing_before_present+0x288, x8 reloaded from the
  slot the failure path had just zeroed). The loop now ends the walk when it gives the feedback up, and the
  call re-checks the pointer at the last moment. 1.2.5 carried the same bug and got away with it only because
  1.2.6's other edits changed the compiler's register choices - the reload turned a latent trap into a certain
  one.
- **Frame generation, actually making pictures on the 120 Hz panels.** On the X6882 the panel was voted 120 Hz
  for frame generation and the game held on its VBlank - and its frames took 1 and 2 VBlanks in turn, a count
  that makes no whole number of the display's periods, so the presenter left every buffer unpaced ("each
  picture shown when ready") and the generator, which reads that cadence (2 or more vsyncs a frame) to decide
  whether to make pictures at all, never made one: 0 of 2950 in the log's minute, "not at half the refresh
  rate or less" while 60 is exactly half of 120. The drops of a GPU-bound game then read as raw judder on the
  120 Hz panel. The presenter now falls through to the cap's own cadence when the VBlank count makes no whole
  number: 2 vsyncs a frame at a 60 cap on 120 Hz, the generator makes its pictures, and the drops are smoothed
  instead of doubled. (It still gives up by itself when the GPU cannot hold the game plus the made pictures.)
- **The measured cadence, whole fractions only.** The 1.2.6 gate engaged a measured cadence a quarter under
  the refresh - but its fractional branch (2 and 3 vsyncs in turn at a measured 45 to 54 of a 60 cap on 120
  Hz) replaced the cap's steady grid with an alternation the made pictures then chased. A measured rate now
  takes the cadence only when it really is a whole fraction of the refresh (30 of 60, 40 of 120); anything
  else leaves the cap's cadence - or "shown when ready" - alone.
- **The bloom: unchanged, and the 1.2.6 report explained.** The X6882's log shows the 1x narrow chain ran
  clean - the scaled tile draw made its pipeline, not one error, the frame cost the same as the internal-
  scale chain's - while the app died mid-glow of the crash above, twice in a row. "Broken" was the crash's
  work, and the crash is fixed. The scaled tile draw now also says plainly in the log that it made its
  pipeline ("the scaled tile draw made..."), so the next log tells which transport the glow's tiles took;
  MH4N_NARROW_BLOOM=0 in launch.txt's env= still turns the 1x chain off for an A/B against 1.2.5's
  internal-scale chain.
- The damage numbers are 1.2.6's, unchanged: the mod's own geometry (the 11.25-of-240 cell, the 0.7-cell
  advance, the stack, the star at the number's top-left). Their "don't work as intended" session is the
  crashed one; if they still look wrong in 1.2.7, send the log and a screenshot of a hit - the log's renderer
  counters and the picture together say which part of the draw to chase.

It installs over 1.2.6-g100. Your code library stays valid.

## 1.2.6-g100

The bloom smooth and leak-free, the numbers exactly the mod's own geometry, and the frame drops no longer read as lag.

- **The bloom: the 1x buffers back, drawn by a shader instead of a blit.** The engine's own bloom chain draws
  its narrow buffers (64, 32 and 16 wide inside the wide scene target) at the 3DS's own 1x again - a ninth of
  the pixels at 3x, which is what made turning bloom on laggy: the chain paid the internal scale's pixels for
  every pass. The tiles now reach the scene's image by a fragment that samples linearly (the same code path
  every other scaled draw of the renderer takes), not the scaled linear vkCmdBlitImage of 1.2.4 that the
  phone's driver mishandled - that blit was the leak and the glitch, and it is gone. If the draw cannot be
  made the blit is still the fallback; `MH4N_NARROW_BLOOM=0` in launch.txt's env= turns the whole thing off
  as 1.2.5 shipped it.
- **The damage numbers: the mod's own size, spacing, stack and star.** The Wilds style is now the m4-mods
  layout's geometry, not an approximation: a digit's cell is the curated 11.25 layout units of the 240-unit
  screen (4.7 % of it at medium - 1.2.5's was 6.4 %, "still too big"), the digits advance 0.7 of the cell
  with their flares overlapping as the atlas draws them (1.2.5 multiplied the cell's aspect in again and
  squeezed them text-tight - "looks like plain text"), and the sprites' grey luminance is folded into the
  alpha so the tint stays pure gold, white or grey at every size with no black fringe at the edges. The
  invented sizing is gone: no ladder by the damage, no crit's own size, no horizontal jitter - the mod has
  none of them; one number, one size. The stack the tuning ships is drawn at last (a number within 14 layout
  units of one younger than 0.35 s goes 1.05 digit cells higher, at most four - a combo on one part reads as
  a rising column), and the crit's star flares at the number's top-left corner as the mod anchors it (3.0
  cells wide, its bright core 0.6 square), not under its centre.
- **The frame drops no longer doubled into judder.** A game holding 45 to 58 of a 60 cap is a game with
  frame drops, not one that cannot hold its cap - but the presenter's measured cadence treated it as one,
  holding every buffer for its slot's whole time: the drops' uneven arrival spread over more vsyncs read as
  judder on top of them, twice the lag of the khorne build's "shown when ready". The cadence now engages
  only when the game runs a quarter under the refresh rate or worse (30 of 60, 40 of 120); above that each
  picture is shown as soon as it is ready, and the presentation margin never exceeds one vsync. The drops
  stay as short as the frames that made them, and the input reads the sooner.
- The other styles (Classic, Outlined, Compact, Burst) are untouched, and the colour grades of 1.2.5 are as
  they shipped.

It installs over 1.2.5-g100. Your code library stays valid.

## 1.2.5-g100

The bloom's glitch gone, the numbers exactly Wilds', and the colour grades working at last.

- **The bloom, back as 1.2.3 drew it.** 1.2.4 drew the engine's bloom buffers at the 3DS's own 1x and brought
  their tiles into the scene's image by a scaled linear blit - the glow glitched on this phone (the blit
  itself, between images of different scales, is what the driver mishandles; the bookkeeping around it was
  checked and holds). The narrow buffers and their blits are off by default now: the engine's chain draws at
  the internal scale exactly as before, the glow as it always was. `MH4N_NARROW_BLOOM=1` in launch.txt's env=
  tries the 1x road again for the day a driver update takes it.
- **The damage numbers, the exact MH Wilds look.** The Wilds style now draws the very sprites of the
  m4-mods project's Wilds damage numbers (the same atlas its built mod ships, Open Sans digits with the
  game's outline), not a font stretched over the game's picture: gold (255, 196, 64) on a weak spot, white on
  a standard part and on fixed damage (the gunlance's shells, the bombs), grey (150, 150, 150) on a bounce or
  an armoured part - and the critical hit's four-point star in deep pink (255, 80, 170) with its bright core
  (255, 240, 250) under the number, as the mod anchors it. The motion is the mod's own faithful tuning: the
  number pops in at 1.45 of its size and settles over 0.12 s, rises 16 layout units over its life, fades over
  its last 30 %, and a combo on one spot stacks a step higher per hit. The size still follows the damage, the
  spike of 1.2.4 is gone with the font, and the other styles (Classic, Outlined, Compact, Burst) are as they
  were.
- **The colour grades, applied at last - and honestly tuned.** The colour filter's shader for the texture
  path was 2.6 KB in a 2048-byte buffer: truncated mid-function, it never compiled, and the grade rows
  (ACES, Vibrant, Punch, Realism, HDR) changed nothing on that path while saying they did. The source is
  assembled without a fixed buffer now, and the two broken grades are retuned: Realism a real filmic S-curve
  you can see (0.55 of the curve, the colours calmer at 0.88, the shoulder on the highlights), HDR the
  HDR-on-SDR look with the exposure up at 1.15, the filmic shoulder holding the highlights' detail, and the
  colours stronger at 1.18 so the brightness does not wash them out.
- The shadow and cave glitch reports of 1.2.4: the shadow map's own path is untouched this round (the
  compare, the biases and the write pass are as 1.2.3's, which the player's log showed clean); if it remains,
  the log's renderer counters (gear, System, Share log) say where, and it gets its own round.

It installs over 1.2.4-g100. Your code library stays valid.

## 1.2.4-g100

The engine's own bloom, at the 3DS's own resolution - and the numbers sharp.

- **The bloom, as the game draws it, for a ninth of the pixels.** The app's own bloom of 1.2.3 never drew
  on this phone, and its tuning rows never changed anything on any phone - both are gone (the rows, the
  chain, the drawn-by choice; the game's own Bloom switch stays, and the depth of field never left).
  What is new is under the engine's own bloom: the engine keeps its chain exactly as it drew it, but the
  buffers it blooms into - the 64-, 32- and 16-wide inside the wide scene target - are drawn at the
  3DS's own 1x whatever the internal scale: at 3x the chain pays a ninth of the pixels, and the glow is
  the resolution a real console's was. Their tiles reach the scene's image by a scaled blit, linearly.
  On this phone that is most of the bloom's cost gone while it looks the same as it ever did.
- **The damage numbers, sharp and slick.** The numbers were drawn with the interface's font, baked at
  32 px and stretched up to four times that - a blur at exactly the sizes that matter. They now draw
  with a scalable font, crisp at every size (the pop-in spring, the rise, the fade and the wobble as
  before). The bigger numbers are smaller: a critical hit's 1.45 became 1.15, the damage ladder caps at
  1.3 (a big crit reaches 1.5 of the base, was 2.75), and the crit's own extra jump is gone - the
  spring's overshoot is the punch. And where a hit lands, a SPIKE now: eight sharp rays out and gone in
  a fifth of a second, in the hit's own colour with a white core - the mark of the hit at its place,
  where the soft blob of 1.1.5 was not a mark.
- **The colour grades apply at once.** The Realism and HDR rows (all the grade rows) changed the
  setting but nothing read it until the menu closed and saved - while their help said "applies at
  once". Now the row itself is what the screens show, the moment it moves.
- The white lines in dark corners: the app's own bloom of 1.2.3 drew its glow from rows the picture
  never covered, which is where its white came from. It is gone with it; if a line remains in the
  engine's bloom, send the log - the renderer's counters will say where.

It installs over 1.2.3-g100. Your code library stays valid.

## 1.2.3-g100

The bloom decided by this app, and two colour grades more.

- **The app's own bloom (Bloom drawn by).** The engine's bloom is the 3DS's own: its quarter-resolution
  buffers live inside the wide scene target, and every pass of its chain pays that target's whole
  width - about 15 FPS on this phone, and the pass cannot be toned (the 1.2.2 row scaled the buffers'
  copies, but the composite reads the glow through the scene texture's own rows, so nothing it scaled
  was anything the glow read - the log of 1.2.2 proves it: the row swept 200 % to 5 % with the
  picture unchanged). Now the row "Bloom drawn by" (Graphics, under the Bloom switch) chooses: the
  engine's own (as before, as a 3DS draws it), or This app's (fast) - the engine's chain skipped
  whole and this app's own glow drawn in its place, exactly where the engine's would have drawn: the
  bright parts thresholded into a quarter-size buffer of this renderer's own (whatever the internal
  scale), blurred apart and together, added back over the picture. A fraction of the engine's cost,
  none of its copies, twin or write-backs. The Bloom brightness row is that glow's strength - and at
  0 % the glow adds nothing while the whole chain costs nothing. The depth of field and every other
  filter run either way: only bloom's pass is replaced (the console's own cheat took the depth of
  field with it; this does not). The glow's shape: threshold 0.62 to 0.92 on the picture's
  luminance, the picture's own colour above it, a wide soft blur.
- **Realism and HDR, colour grades.** The Colour grade row grows two: Realism, a natural film's look
  - a gentle contrast curve, the shadows lifted a touch, the colours a hair calmer; and HDR, the HDR
  look - the exposure up and the highlights compressed with their detail kept (the filmic shoulder),
  the colours a little stronger. This phone's panel is SDR: an HDR picture cannot leave it as it is,
  so the HDR row is the tone map an HDR picture takes when it is shown on one - the look, honestly
  named.
- **ASTC, and why nothing changed for it.** The KTX2 texture-pack work of 1.2.2 only touches packs
  that bring .ktx2 files; without an HD texture pack there is nothing to compress, so nothing to
  see. It is in for the day a pack is used: a quarter of the memory on this phone's GPU.

It installs over 1.2.2-g100. Your code library stays valid.

## 1.2.2-g100

The bloom row that was still for show, and the texture packs' memory on this phone.

- **Bloom brightness, the real road.** The row scaled the PICA's blend constant, believing the engine's
  composites read it; they do not. The composite is a replace-write: its picture and glow are computed
  whole in the fragment stages from the bloom's own small buffers (64, 32 and 16 pixels wide, inside the
  scene target's rows), and the glow's brightness rides those buffers' colour, not any blend factor - the
  row changed nothing on the phone, exactly as the player said. Now the buffers are what it tones: a
  buffer a quarter of the scene's width or less, sampled by a draw into the scene itself, is sampled
  through a copy scaled by the tone (one small pass over it, only while the tone is not 100); the
  buffers' own colour - the chain's next passes, the write-backs, the next frame - is the game's own,
  untouched. At 100 nothing is drawn at all; at 0 the glow adds nothing while the chain still runs. The
  depth of field's blurred copy tones with it: its composite is the same shape on the same road.
- **The bloom's cost, less of it.** The chain's first downsample read "every row of the scene target",
  so the bloom buffers' tiles were copied into it every frame (about 110 small copies, or the tile pass's
  draw, at 3x) although the downsample's coordinates reach the picture's rows only. Now every read of a
  target as a texture narrows its rows to the rows its coordinates reach, as a replace-write's read
  already did - the buffers' tiles are not copied in for the downsample, and a read that cannot be told
  apart still takes the whole target.
- **Texture packs in the phone's own blocks.** A KTX2 file of Basis Universal's (ETC1S or UASTC) with its
  rows bottom-up is now transcoded to ASTC 4x4 and the GPU samples the blocks themselves: a quarter of
  RGBA8's memory, where before the phone decoded every one to RGBA8 (the same memory as the PNG). Every
  Mali of these phones has ASTC; a PC keeps its BC7, and a file whose rows run top-down still takes RGBA8
  (blocks cannot be turned over). The log says which, per pack and in the run's summary.
- **The renderer at -O3.** The APK build now compiles the renderer's own modules (native/src/gpu/...) at
  -O3 - the hook the build kept for exactly this - where the rest keeps RelWithDebInfo's -O2 and its
  debug info for the log's addresses.

It installs over 1.2.1-g100. Your code library stays valid.

## 1.2.1-g100

Three things the players asked for, found and fixed: the slowdown after a few quests, the Bloom row that
still did nothing, and multiplayer's connecting troubles.

- **The slowdown after a few quests.** Every quest left its framebuffers behind and the renderer never let
  one go: area by area, format by format, they piled up - their memory, and the walk of them every drawing
  command takes, grew quest by quest until the game felt slower and slower. Now the ones the game has not
  looked at for about fifteen seconds go, whole (their images retired); one that comes back is made again
  and loaded as before. The screens' own stay, and one that still owes a write-back stays.
- **Bloom brightness, three real causes, all fixed.** An old 1.1.9 ini's percent (50) was read as the scale
  at startup - the glow doubled where the row said dimmed; the row's live preview never showed at all under
  the open menu (the game is held there, and only the game's own frames carry the value to the renderer -
  it runs a moment now, as the HUD's size does); and the blends the shader computes for itself read the
  blend colour at the game's own value, unscaled - now they are toned with the rest.
- **Multiplayer, connecting.** A hub join that fails now says the hub's own words (the host did not answer),
  not the room's advice to open a UDP port you do not have; joining a Gathering Hall through a hub waits
  twice as long (the relay's round trips are slow, and 5 s cut the handshake short); a stray socket wakeup
  no longer ends the tunnel as if the host had closed it; a hub server whose address moves (a dynamic name)
  no longer silently loses its datagrams until the link dies; the hub list's send obeys the row's 4 s
  budget; and a channel's receive queue drops the oldest when it fills, as the console's own buffer does
  (before it grew without end through a long load).

It installs over 1.2.0-g100. Your code library stays valid.

## 1.2.0-g100

The upstream developer's 1.0.2.6, merged with ours - and the Bloom brightness row's real fix.

- **The upstream's 1.0.2.6 is in.** Monster health by the number of hunters on a Gathering Hall quest
  (in someone else's hall, its host's values for everyone), Caravan quests in the Gathering Hall with L / R
  at the counter, small monsters synced, Mipmaps, the MHXX rows (Grass; Skip scenes with A; Eat and drink
  faster), less work for the renderer, and the fixes (End the wait online waits for every player of this
  app; the new default hub server; PC folders with non-English letters).
- **Bloom brightness, the fix at last.** The row never worked as intended: it wrote its percent (100)
  where the port reads a scale (1.00), so every value came to the clamp's top (2.00: double brightness)
  or never reached the renderer at all - it could only ever double the glow, never dim it. The row now
  writes the scale the port reads (an old ini's percent is still understood), and the glow under the open
  menu follows the row at once, as it was always meant to.
- Our own of the merge: Anisotropic filtering and Mipmaps both kept (the two rows sit together under
  Graphics & Audio), and the fork's frame pacing, FSR 1 fixes, SGSR 1, the Wilds damage numbers and the
  bloom tone ride on top of the upstream's renderer work unchanged.

It installs over 1.1.9-g100. **Build your code library again** - the upstream's 1.0.2.6 needs a new one
(small monsters sync online), and this release is built on it.
## 1.1

Install over 1.0.2.7. **No need to build the game code again.**

1.1 brings the suggestions chosen from #mh-suggestions and the fixes for what you reported in #mh-bug-reports after
1.0.2.7. The code library is the same as 1.0.2.6's and 1.0.2.7's. On a phone, install it over the app you have: your
save, your settings, your control profiles and your library stay as they are. On PC, unzip `MH4U-PC-1.1.zip` over your
MH4U folder: the game code you built still works, and your save stays in `%APPDATA%\MH4U`.

### New: controls

- **A picture on every button:** the menu pad's tabs (L and R) and SELECT take a picture too, and the editor moves and
  sizes the tabs and SELECT one by one.
- **Picture sets, by name and by weapon:** a picture named after a button goes on that button by itself when you add it:
  `<button>.png`, such as `attack.png`, `dodge.png`, `guard.png`, `sheathe.png`, `stick.png`, `stick_knob.png`,
  `menupad.png`, `ml.png` or `combo1.png` (the editor's **Picture** window shows each button's name). With a weapon in
  front, `<weapon>-<button>.png`, it shows only with that weapon in hand: `gs`, `ls`, `sns`, `db`, `hammer`, `hh`,
  `lance`, `gl`, `sa`, `cb`, `ig`, `lbg`, `hbg`, `bow` (for example `gs-attack.png`, `bow-fire.png`). On Android the
  pictures screen adds a whole folder at once; on PC you pick several files. The names are the same in the MHGU, MHXX,
  MH4U and MH3U ports, so a set can be shared; export a profile to share it with its pictures.
- **Letters over a picture:** each button's **Letters** (in the **Picture** window) draws its letters, such as "A+X",
  over your picture.
- **Named control profiles:** a profile's page has **Name**, and the name shows in the lists (Bow, Lance, Emulator...).
- **Auto-run button** (gear, **Controls**, **Buttons on the screen**, off as it comes): a tap starts a run that keeps
  going by itself; another tap, the stick, the weapon or a menu ends it.
- **ZR opens the chat in towns:** the touch ZR in a town opens the chat with the keyboard up, to write a line at once.
  In a quest it is still the kick.
- **The menu pad at the controls' opacity:** in single-screen mode the menu pad and its tabs were drawn a third as
  strong over the game's menus, hard to see.
- **Confirm and Back in menus** (gear, **Controls**, **Buttons on the screen**, on as it comes): with a menu of the
  game's open and the touch screen hidden, two plates, **Back (B)** and **Confirm (A)**. They don't show where the
  screen already has those buttons; with this port's one screen they go at the bottom left, beside its help line.

### New: graphics

- **SGSR 1** in the **Upscale filter** (gear, **Graphics & Audio**): Snapdragon Game Super Resolution 1 scales the top
  screen up in a single pass, lighter than FSR 1, on any GPU. **SGSR 1 sharpness** sets how sharp its edges are (80 %
  as it comes). On a phone the filter also has **Sharp pixels**, as on PC.
- **3D resolution above the screen's:** 125, 150 and 200 % (supersampling), shown in red with a note: more GPU and
  memory; it can lower the FPS, heat the phone or close the game, at your own risk.
- **Vignette** (gear, **Graphics & Audio**, **Colour**, off as it comes): the top screen's corners darker, 0 to 100.
  Never over the touch screen or the app's menu.
- **Heat limit** (Android; gear, **Graphics & Audio**, and on the builder's screen, the same setting): **Normal**, as it
  comes, for phones, or **High (fan)**, with a warning, only for devices with a fan such as gaming handhelds. With High
  the game keeps its threads off the power-saving cores and raises the clocks sooner, and the phone build goes one heat
  step further and pauses with the battery at 52 °C instead of 47 °C. On a phone without a fan it can get too hot and
  drain the battery faster.
- **FPS counter size:** Small, Medium (as it comes) or Large, as in the MHGU port.

### New: hunting aids, online, your files

- **Weapon tree: show what's ahead** (gear, **Graphics & Audio**, **Screen and HUD**, **Hunting aids**, off as it
  comes): the weapon tree names every upgrade of the line, with its stats and materials, instead of a "?" after the
  next step.
- **Invite from the chat:** the chat's options (its gear) have **Invite to this room**, and your friends join with one
  tap. **Join this room** shows only on lines of this game, and the chat names the games the same way in the four ports.
- **A question about mods before going online** (gear, **Multiplayer**, **Warn about mods**, on as it comes): once a
  session, before you join or host a room or a hub, it names the mods and cheats you have on (the other hunters see
  what they change): **Turn off the cheats and go on**, **Go on with them** or **Cancel**. It never stops you from
  playing online.
- **The chat window** is sized from either bottom corner, each one a thumb's size.
- **Your save backed up** (Android): at the first start after an install or an update, and once a day while your save
  is in the app's own folder (an uninstall deletes that one), a copy of it goes to `Documents/MH4U/backups` (without
  access to that folder, to the app's `save_backups`). The last 5 of each kind are kept.
- **Visible folder** (Android; on the builder's screen): `Documents/MH4U`, or a folder you choose, keeps the builder's
  downloads (`tools`: Python and Zig are not downloaded again after **Delete the tools**, a reinstall, or on another
  phone with a copy of the folder), copies of the logs (`logs`) and your save's backups (`backups`). Android/data can't
  be opened on most phones; this folder opens with any file manager. It needs access to all files (Android 11 and
  newer) or the storage permission (Android 10 and older); without it everything stays in the app's folder, as before.

### Fixed

- **The phone's keyboard closed the game on Android 10 and 11** (the chat, a local hub's name, the character's name):
  the first key called something Android only has from 12 on. To be confirmed on those phones.
- **Map a controller:** while it was being mapped, the controller's A worked as Back and its B chose Skip. The menu no
  longer reads the controller you are mapping.
- **30 FPS felt choppy on Android 12 and newer:** the app asked the screen for 30 Hz, and some phones then went between
  30 and 60 Hz now and then. It never asks for less than 60 Hz now, as the display mode the app picks.
- **Adreno 610 slower since 1.0.2.7 (30 → 20 FPS):** the Adreno fix's 3x floor applies only with its V@05xx drivers,
  where the GPU got lost; with a newer driver (V@0615) the 3D resolution is the one you choose. The log says the driver.
- **Online, Sync small monsters:** each small monster gets its own state back as you walk out of an area, 5 to 35
  frames before the game lets them go (before, when the area changed, which could be too late). To be confirmed by the
  players who still saw the crash online.
- **One screen, a crash in a hunt** ("interpreting 005DEB68 ... not recompiled code", issues #114 and #115): the one
  screen called a function of the game that a code library may not have. Now it only calls the ones the library has,
  and the log says so.
- **The builder's screen and the notices:** a button's label is no longer cut off; the button grows with it.

## 1.0.2.7

1.0.2.7 fixes what you reported in #mh-bug-reports after 1.0.2.6. **No need to build the game code again:** the code
library is the same as 1.0.2.6's. On a phone, install it over the app you have: your save, your settings, your control
profiles and your library stay as they are. On PC, unzip `MH4U-PC-1.0.2.7.zip` over your MH4U folder: the game code you
built for 1.0.2.6 still works, and your save stays in `%APPDATA%\MH4U`.


### Fixed

- **Online, a crash when changing areas with Sync small monsters on:** the sync left its marks on the small monsters of
  the area you were leaving, and the game could close while it unloaded them. Now only the small monsters of your own
  area are synced, only while another hunter is there, and each one gets its own state back as soon as you leave.
  Sync small monsters stays on as it comes.
- **Single-screen mode with the touch screen hidden felt choppy:** in a quest the app sometimes took a picture of the top
  screen for one of the hidden touch screen's and left it out, so about 1 frame in 4 repeated the one before. Those
  pictures are drawn now: at 30 FPS the long stutters (over 50 ms) are 2 to 4 times fewer, as smooth as with the touch
  screen shown.
- **The FPS counter tells the pictures you see:** when fewer of them reach the screen than the game makes, it shows both,
  for example "30 FPS (21 shown)".
- **Adreno 618 and Adreno 610 on their system driver (Vulkan 1.1):** the 618 drew coloured bars and blocks over the 3D
  picture at a low 3D resolution (#112), and the 610s closed with a lost GPU, nearly always at 1x or 2x. Both now get
  the Adreno fix's 3x floor, as the 619 does. It costs some speed on the 610: if your phone shows no bars and doesn't
  close, you can turn it off (gear, **Graphics & Audio**, **Advanced**, **Adreno fix**: Off). A driver of your own
  (Turnip) isn't affected.
- **PowerVR GM9446, a black screen with sound:** its shared picture buffers came back empty, so the screens now reach
  the display as pixels read back. To be confirmed by players with that GPU.
- **Huawei Maleoon 910, a crash while building graphics:** its compiler closed the game with several graphics built at
  once; they are built one at a time now, as on PowerVR.
- **A menu that flickered or showed an old picture:** a menu that changes only a few bytes of what it draws (the weapon
  stats, for one) could slip past the check that tells changed graphics apart. Small pieces are now compared whole.
- **Hubs over mobile data:** the hub server's name is looked up with a time limit (the last address that worked is used
  if the lookup doesn't answer), every address is tried, a failed try comes again after 5, 10 and 20 seconds and then
  every 30, and the log says why it failed.
- **Build on this phone and the heat:** a hot phone now builds slower (fewer workers at once) instead of pausing for good.
  It only pauses with the battery at 47 °C, for up to 5 minutes, and **Go on anyway** goes on at once. If Android stops
  the app during the build, the build starts again by itself (up to 3 times), and when you open the app again.
- **What you type stays out of the log:** while you type, the log no longer records the keys, and never letters, numbers
  or symbols.
- **System bars hidden again after a notification,** on phones where they stayed on screen: when the game gets the focus
  back, or within 3 seconds (not in a window or in split screen).
- **Controllers:** one that calls itself "Consumer Control" but has sticks and ABXY counts as a controller, and a
  controller in keyboard mode is told with a notice.
- **A controller removed while playing no longer closes the game.**
- **Touch, a slide from R to X:** the wait after R is now long enough (700 ms) for the Insect Glaive's kinsect, and only
  with the Insect Glaive: with any other weapon a slide from R presses the next button at once.
- **Touch, the item bar's arrows** each bring the item on their own side (they were swapped).
- **Touch, R while running:** a control that presses R while the stick's run holds it reaches the game as a new press.
- **Smithy's weapon tree, Upgrade:** the weapon shown is the one the Smithy has selected.
- **Move the HUD:** the monster health bars are dragged from where they are drawn.
- **Game files:** an encrypted or cut-short copy of the game is told before a build, with what to do, and a library made
  for another game, version or update says so.
- **PC:** on Proton or Wine (Steam Deck, Linux) the game code builder runs from a folder of its own and says clearly when
  it can't run; where the system has no vertical-blank wait, the pacing follows the monitor's refresh rate; and a window
  that stays black for a minute switches to showing the picture another way.
- **Single-screen mode:** Player Info is shown small in the top-left corner, and the Wycoon's trade panel whole (to be
  confirmed).
- **Wide picture, the Smithy:** under a shop's list the 3D picture keeps the console's size, so the weapon is drawn in
  its box.
- **Frame generation, a smear beside a moving hunter:** where the hunter or a monster moves one way and the ground
  another, each pixel of the made picture now takes the motion that fits it, so the ground no longer drags along with
  them. On the same pictures, about a fifth fewer badly made spots.
- **Adreno 650 and others on a Vulkan 1.1 system driver, rectangles in the bloom:** every pass now covers its whole
  picture. To be confirmed by players with that GPU.
- **Back on the system's GPU driver after one of your own,** the error screen came until
  `user/cache/pipelines/driver-*.bin` was deleted by hand: the pipelines the driver saves are now kept for the driver
  that made them, and another driver's file is deleted by itself. The first start after this update makes them again
  once.
- **Game files screen after an update:** the line about a code library of another version now says why (each version
  brings its own game code) and points to **Build on this phone**.
- **Logs:** fewer repeated lines (the local network's "Not connected yet" a few times, the missing addresses on one line), and a minute with no picture while the game is busy says where the game was.

## 1.0.2.6

**Build your code library again.** Unlike 1.0.2.5, this version needs a new one: small monsters are now synced online
(below), and that changes the game code. The first time you open 1.0.2.6, the app says your library is from another
version: tap **Build on this phone** (or build it on a PC with this version's tool, as in step 3, and copy both files to
your folder). On PC, `MH4U.exe` says the same: press **Build the game code on this PC**, then **Build** (the tools are
already there if you built it on this PC before). Your save, settings and control profiles stay as they are.

1.0.2.6 brings MHGU for Android's online options, three rows of the MHXX port, fewer graphics built again, Mipmaps and
less work for the renderer.

### Online, as in MHGU for Android (gear, **Multiplayer**)

- **Monster health** (a new page): the large monsters' health in the Gathering Hall's quests by the number of hunters on
  the quest, one value each for 1, 2, 3 and 4 hunters (x1.00 is the game's, as it comes). It applies from the next quest.
  In someone else's Gathering Hall its host's values are used, so everyone fights the same monster (between players of
  this app; players on Azahar see the game's health).
- **Caravan quests in the Gathering Hall** (on as it comes): at the hall's counter, L or R while the quest cards are shown
  switches to the Caravan's quests (1 to 3 stars at the Low Rank counter, 4 to 10 at the High Rank one), to play them
  together; L or R again, the hall's. One your save hasn't unlocked shows, but the game won't let you take it. Everyone
  who joins needs this on too. Their large monsters' health: **Caravan quests in the Hall** (x2.00 as it comes, on the
  **Monster health** page), then the hunters' value.
- **Sync small monsters** (on as it comes): in a quest with others, the first hunter in an area runs its small monsters
  and the others see the same ones in the same places. Before, each phone ran its own, so they were somewhere else on
  each. Everyone needs it on; off, each one runs its own again. This is why the code library is new.

### From the MHXX port

- **Grass** (gear, **Graphics & Audio**, under **Effects**; on as it comes): off, the grass fields that cover the ground in
  some maps aren't drawn, for a weak phone. It applies at once.
- **Skip scenes with A** (gear, **Gameplay**, **Comforts**; on as it comes): while one of the game's scenes plays (the
  story's, or one as you arrive somewhere new), A plays the rest of it in a moment. Everything in it still happens, in
  order.
- **Eat and drink faster** (gear, **Gameplay**, **Comforts**; off as it comes): potions, drinks and meat as fast as with the
  Speed Eating skill, without having it; **Faster still** makes drinks even quicker. You still can't walk while drinking.
  It takes the place of the two eating cheats earlier versions added to your cheats: they are taken out, and if one of
  them was on, the comfort comes on the same way.

### Graphics

- **Fewer graphics built again:** the game loads its vertex programs over each other, so a program that came after a
  longer one looked new, and the graphics that use it were built again while the picture waited. Now a program is known
  by the part of it the game runs, and the picture is the same. The first start after the update builds the saved list
  of graphics again, once.
- **Mipmaps** (gear, **Graphics & Audio**; on as it comes): far textures are drawn from the smaller copies of them the
  game keeps, with the game's own filters and level of detail, as the console draws them: far ground, walls and grass no
  longer shimmer when the camera moves. Off: every texture at its full size, as before. It applies at once.
- **Less work for the renderer:** the part of the drawing that runs on the processor does the same work in less time
  (fewer checks and copies for each thing it draws), and before using an image the graphics card no longer waits for a
  stage of work the renderer never gives it. The picture is the same. Where the processor held the renderer back, that
  is more frames; on a phone that already reaches its screen's rate, nothing changes.

### Fixed

- **End the wait, online, now waits for everyone:** after a quest with others, holding ZL+ZR (gear, **Gameplay**, **End the
  wait (held)**) ended the wait only for whoever held it: that player went on to the rewards while the others still
  stood in the map, waiting. Now the wait ends once every player of this app in the quest has held the buttons, as the
  option's help says and as in MHGU for Android. Alone, it still ends at once.
- **Hubs on the default server:** the default hub server is now `meoli.viewdns.net`, run by Klark231, a player of the
  community (not by this project), and it hosts MH4U's hubs. The one before, run by MHGU's players, only lists MHGU's
  hubs: it answered that the app speaks another version and the app said it "did not answer", so MH4U's hubs never
  worked there. If you kept the default, the app moves to the new one by itself; a server you typed stays as it is. A
  server that doesn't host this game's hubs now says so (in **Check hub server**, when creating a hub and when joining
  one) instead of "did not answer".
- **PC, a folder with letters outside English:** with `MH4U.exe` in a folder whose path has letters such as é, ñ,
  Cyrillic or Japanese, on a drive without short (8.3) file names (most drives other than C:), the game didn't read the
  options it keeps in `user\mh4u.ini` (the comforts, the hunting aids, multiplayer and the rest) and played with their
  defaults. It reads them now.
## 1.1.9-g100

It installs over 1.1.6; your code library stays valid.

THE BLOOM, THROUGH THE ORIGINAL PORT, AS YOU ASKED. The "Bloom (tuned)" is gone - the row, its
strength and threshold sliders, the whole tuned chain, removed. What glows now is the game's own
engine bloom, the 3DS's own pass, running again through the original port: the game's Bloom row
works again, at once (1.1.6 had forced the engine's pass off, and on your phone the row changed
nothing - your log this round shows you toggling it four times with no effect).

A SIDE OPTION FOR ITS INTENSITY, your ask: "Bloom brightness" (Graphics and Audio > Upscale
filter's page), 5 to 200 %, 100 exactly as the game draws it, lower dimmer - the glow toned as it
is drawn, the game's own values untouched. It applies at once, live under the open menu.

Note, honestly: the engine's own bloom pass costs about 15 FPS on this phone (the 3DS engine's own
work; the Bloom row that turns it off is yours - the brightness row only tones what it draws).

## 1.1.6-g100

It installs over 1.1.5; your code library stays valid.

The bloom is YOUR plan this time, and the log you sent proved it: with the game's engine bloom on, your
phone ran 39-43 FPS; the moment it went off, 54-57. The engine's bloom costs your MT6789 ~15 FPS - so it
never runs again (the port skips its pass for good). The Bloom row (Screen filters, Gameplay's settings)
now means OUR tuned bloom: on (as the app comes), the quarter-resolution chain with a VERTICAL mask, your
own numbers - the sky's top band at an eighth of the strength ("a quarter of a half from native"), the
ground's bottom band nothing at all, the middle (weapons, monsters, fires) in full; strength 90, threshold
62 by default, both rows beside it. A weapon's shine glows plainly; the sky whispers; the ground stays
dark. Off: neither bloom.

The numbers' look is Wilds' own, alive: each one lands with a spring (easeOutBack: it pops past its size
and settles back, a wobble as it lands) instead of a flat fade-up, at whole pixels (sharp - a touch
smaller, 0.85 of the size, "not too small but sharp enough"). Fixed damage now reads in square brackets
[25], a hard part wears a slashed ring (the null sign - a part that takes nothing), a negative crit gets
its minus line and a positive one its star.

Not finished this round (next release): the accuracy work (splitting same-frame multi-hit drops into
per-hit numbers) and motion smoothing in frame generation - both documented in PHASE-8-LOG as the next
steps; the damage math itself is unchanged from 1.1.5.

## 1.1.5-g100

It installs over 1.1.4; your code library stays valid.

The verdicts this round pointed at the model itself, and the research said the same: this is the rework, with the
game's own damage numbers (the MH4U damage formula, the hitzones of its 104 monsters) as the reference.

- **The parts finally keep their identity, and the colours follow.** 1.1.4 told "the same part" by the hit's
  world place - but the monster moves, so a walking Great Jaggi's head was never the same head twice, the part
  never got its three hits, and every number came white (only Wyvern's Fire showed: it alone is fixed damage).
  The part is now told by its OFFSET from the monster's centre, which travels with the body: the head stays the
  head while it walks, turns and limps. The cuts sit at 1.15 / 0.85 (the 104-monster hitzone dataset's own
  head-to-body ratio is 1.57 at the median; Great Jaggi's head is 75 cut to its body's 48): a head combo over a
  body run shows yellow every hit, a shell-leg run grey-white, white between - as Wilds shows them (white a hard
  part, yellow a soft one, red fixed damage).
- **Shells and Wyvern's Fire read as the fixed damage they are.** The game takes no hitzone from them
  ("no matter where a shell hits", GameFAQs' gunlance FAQ), so no part's word means anything on them: a run of
  hits that sits flat (every hit within 8 % of the last) and under the monster's run is a shelling - red, the
  fixed-damage colour, from the fourth shell on. Poison, bombs and the barrels keep their own red as before.
- **The size is the damage's own, absolute - every monster and every weapon the same ladder.** 1.1.2-1.1.4
  scaled each hit against its own monster's run, and on a 2600-health Great Jaggi every low-rank poke read "1.0
  of the run" - every number the same size, your "the calculations do not add up". Now 25 damage reads 0.95 of
  the base height, 100 reads 1.35, 250 reads 1.65, 400 and over the full 1.9 - a low-rank Jaggi hunt and a
  high-rank 140 hunt on the same ladder, as in Wilds.
- **The numbers' look is Wilds' own, not plain text.** Each number flashes in where it lands (a soft ring of its
  own colour over its first quarter second), pops from 45 % of its size, rides a thicker outline (12 % of its
  height), rises a fifth of the screen and fades over 1.2 s; the crit's star still sweeps in over its number.
- **The app's own bloom (glow) is removed, by your word.** The glow that was worth having was the game's own -
  the 3DS engine's bloom, in the Screen filters list (Gameplay), which glows the weapons' shine and the sky in
  the picture the app receives already; the app's post-process halo added little to nothing over it and cost
  its quarter-resolution chain. The rows are gone, and an old ini's Bloom=on no longer runs the chain. Your
  mh4u.ini's bloom (the game's own, the Screen filters' "Bloom" row) is the one that stays - it was off in your
  ini; turning that row on is what lights the weapons up.

## 1.1.4-g100

It installs over 1.1.3; your code library stays valid.

Three verdicts from the third log, each with its cause found in it, and the fourth (the fps drop) left alone as
you asked. The damage numbers got the real rework this time - the kind of fix that needed the model to change, not
the numbers.

- **The damage numbers' colours are now the part's, not the hit's.** The old model compared each hit to the
  monster's average and could only flip colour on a lucky hit: white or yellow, grey almost never - what you saw,
  exactly. Now a combo on one part builds that part's own baseline, and the part's baseline against the monster's
  run of hits is the part's softness: a part you always strike that always reads high shows yellow on EVERY hit
  (Wilds' weak-spot gold), one that reads low grey-white on every hit (the hard-part grey), white between - and
  anything with no hit place (bombs, poison, the barrels) is red fixed damage whatever its size (before, a bomb's
  100 wasn't "small enough" so it came out white). A part needs three hits to say its colour; the first are white,
  honestly. The crit star rides on top of this as before (a hit 1.2x / 0.8x the part's own baseline).
- **The Wilds animations are plain to see now.** The number lasts 1.2 s (was 1.0), pops in over a full 0.16 s from
  45 % of its size (was a 0.10 s from 65 % - gone in six frames, read as "plain with no animations"), and rises a
  fifth of the screen on the way up (was a tenth). The crit's number still jumps in bigger with the star sweeping
  over it.
- **The bloom's bright pass has a soft knee.** Your threshold of 95 was a hard cut at 242/255 applied after the
  pass's own 4-tap average - only a sky at 250+ could ever pass it, so nothing glowed: mathematically empty. Now
  the band under the threshold fades in (a knee of 15 % + a quarter of the threshold's range): at your 95 the
  very brightest things still glow (250 and 235 fully, 220 at 70 %), and at 60 the strong parts do - the threshold
  row still means something, and the help says what to lower first if nothing glows. The help also answers your
  question: the app's "Bloom (glow)" and the game's own "Bloom" (Gameplay's Screen filters, off in your ini) are
  two separate things - the glow you want is the app's row.
- **The "line shadows" beside the walls are the sharpeners, softened.** SGSR 1 runs on your phone for the first
  time (1.1.3's fix) at Qualcomm's full EdgeSharpness 2.0, and your FSR sharpness row was at 100 - both are
  over-sharpening, and its ringing is exactly a bright and a dark line along each high-contrast edge. SGSR's is
  1.6 now (crisp edges, no ring), and the FSR 1 sharpness row tops at 95 with the help saying why - your own 100
  is brought down to it.

## 1.1.3-g100

It installs over 1.1.1 and 1.1.2; your code library stays valid.

The player's log was from 1.1.1, and it convicted three more defects - the SGSR upscale filter that never ran on
their phone, the bloom they tested on that path, and 1.1.2's own frame-generation vote bug. All three fixed, and
the damage numbers' last missing piece (the crit) with them.

- **SGSR 1 now works on Mali.** Its shader used `highp` inside expressions (a constructor's qualifier - Adreno's
  leniency, illegal in strict ESSL), and every Mali driver, the player's included, rejected the shader whole:
  "Expected literal or '(', got 'highp'", and the screen silently fell back to bilinear. The qualifiers are gone
  from the three constructors; SGSR 1 compiles and runs where it never could.
- **The bloom works and costs less on the SGSR path too.** The player turned the bloom on while on `Upscale =
  sgsr1` - the one path 1.1.2 didn't fix: it still ran the two full-resolution combine and copy-back passes, and
  with SGSR itself unavailable (the compile failure above) the glow was the only thing those passes did. The SGSR
  pass adds the bloom itself now (as FSR 1's does since 1.1.2): the chain runs to its half-size result, the
  combine and the copy are gone from both paths. And FSR 1's bloom tap had a real bug - its place in the half-size
  picture was computed wrong (twice too far toward the corner: the glow lay on the wrong side of what glowed);
  the mapping is fixed.
- **Frame generation's vote returns.** 1.1.2's vote-follows-verdict code had a units slip (a seconds count
  compared against 1e9 - never true), so once the pictures stopped the display was never asked back for the FPS
  limit: the panel stayed at twice the limit with no pictures being made. Fixed, and a vote now stands 10 s (a
  phone at the edge of making pictures no longer flips the surface's mode every few minutes).
- **The crit star finally fires.** The star's drawing code was there from 1.1 and never once triggered: the crit
  (the game's 1.25x/0.75x affinity roll) cannot be told from a single hit's damage. A combo on one part now gives
  that part its own baseline (the same place struck again: a steady run of hits); a hit 1.2x that baseline is a
  positive crit (the pink star over the number, the bigger number), under 0.8x a negative one (the blue star
  under it). A part's first three hits settle the baseline; a place hit once says nothing - honestly no crit.
  Wilds style only, as before.

## 1.1.2-g100

It installs over 1.1.1; your code library stays valid: there's no need to build it again.

1.1.2-g100 answers the player's second testing (the G99 phone, Infinix X6882): the fps that dropped more than before
and the spots at 20, the damage numbers that never changed colour or size, and the bloom that cost too much.

- **The display's period, read honestly.** Choreographer's timing glitched (one callback late or early), and the
  measured period jumped to nonsense (16.8 ms on a 120 Hz screen in the log): every cadence, margin and frame
  generation gate built on it was wrong - the cadence flapping between 2, 3 and 4 vsyncs, the margin climbing to 25 ms
  against a 16.7 ms cadence, the game at 30-40 where 60 was asked. A new period is taken only after it repeats two
  seconds; a glitch is dropped whole.
- **The frame rate's vote follows the verdict.** With frame generation on, the display was asked for twice the FPS
  limit at the start (120 Hz) whether or not the phone could make the pictures; a phone that cannot, ran the game at
  half what it could with the made pictures' cost on top. The vote is twice the limit only while pictures are really
  being made, and the limit itself again when frame generation gives up or is long stopped.
- **The margin never over the cadence.** The buffers' timestamp query never worked on this phone's driver (268
  EGL_BAD_ACCESS in the log): after 8 failures it is given up, the margin stays at the display's deadline + 2 ms. And
  a raised margin can no longer pass the cadence itself (25.1 ms over a 2-vsync 16.7 ms cadence was every frame
  late, the slots slipping a period each - the 20-fps spots).
- **The damage numbers say what the hit was.** The number's kind was a constant (the colour branches were dead code
  from the first day - the numbers could never change colour): each hit is weighed now against its own monster's run
  of hits - much over it a soft part (yellow), much under a hard one (grey-white), between white, and fixed damage
  (poison, bombs) red. The size moves with the same ratio, continuously: a hit twice the run about twice the size, a
  light one seven tenths. Wilds style only; the other styles are as they were.
- **The bloom costs less than half.** The combine and the copy-back passes (both the picture's full size, on top of
  the quarter-resolution chain) are gone from the FSR 1 path: the glow is added inside the upscale's own pass. And a
  strength of 0 (what the first run wrote) showed nothing at all: turning the bloom on brings a 0 strength to its 35 %
  default the once.
## 1.0.2.5

It installs over 1.0.2, and your code library stays valid: there's no need to build it again.

1.0.2.5 is a small update: less work for the phone in every frame, and two fixes for 20:9 and 19.5:9 phones.

- **Less work for the phone in every frame:** the game's 3D models were copied again for the graphics card in every
  frame, although most of them don't change from one frame to the next. Now each one is copied once and used again
  until the game changes it, and the picture is exactly the same: in the village about 1.3 MB of copies a frame are
  gone, in a quest about 0.4 MB.
- **The monsters' health bars no longer go under the FPS counter:** on 20:9 phones the counter at the top lay over the
  bars. Where the two meet, the bars now go just under it; on narrower screens nothing changes.
- **Move the HUD for touch** (new, on by default: gear, **Controls**, **Touch controls**): while the touch controls are
  on the screen of a 20:9 or 19.5:9 phone, the map the game draws on the main screen (on an expedition, or when the Map
  isn't among your touch screen panels) goes left of the buttons at the top right instead of under them. It can still
  be moved in **Customize controls and HUD**. Off, or with a controller, the map is where the game puts it.

## 1.0.2

Your code library stays valid: there's no need to build it again.

1.0.2 brings MH4U for PC, fixes for what you reported since 1.0.1.1 and a big batch of your suggestions, most of them in both ports.

**MH4U for PC.** The same game folder now plays on a Windows PC: `MH4U-PC-1.0.2.zip` on the release, with its
SHA-256. The Android app's code library stays valid: there's no need to build it again for the phone.

### MH4U for PC (new)

- `MH4U.exe` runs your own copy natively on Windows 10 and 11 (64-bit, a graphics card with Vulkan), with the same
  runtime, settings, saves, mods and multiplayer as the app. The zip has the program only, nothing of the game.
- **The game code is built by the program itself** from your own game and update, on your PC: it downloads Python and
  Zig the first time (about 90 MB, checked by their SHA-256), then takes 10 to 40 minutes, at low priority. **Cancel**,
  **Go on** and **Start over** as on the phone; the code mods in your folder's `mods` go in, as in the app. Later:
  **F1**, **System**, **Game code**, **Build the game code**.
- **Keyboard and mouse:** WASD, the mouse turns the camera, left click attacks, F is A, a tap on Alt locks on, the right
  click is A only with the weapon out; every key can be changed (up to three a button, mouse buttons too); **F2** lists
  your controls over the game; **1** to **4** the touch screen's item shortcuts; **/** the chat. WASD moves the cursor
  in the game's menus; the hunter's name and the chat are typed with the keyboard.
- **The touch screen** beside the top one (the PC's default), under it, in a corner or in its own window, with the mouse
  as your finger; single-screen mode as in the app.
- **Window:** borderless full screen by default, any window or exclusive full screen (**F11** / **Alt+Enter**); the
  picture follows the window's shape live, from 5:3 to ultra-wide; **HUD anchor** for wide screens.
- **Frame rate:** limits up to 240 or **No limit**, VSync on or off; with no limit on the developer's PC (3440x1440,
  6x), 293 to 315 fps in the village, 408 to 420 in the Gathering Hall, 305 to 310 in a quest; the limits hold steady.
  **Starting the game...** shows until the first picture. **Show FPS and PC stats** (Basic, Full). **Upscale filter**
  (Smooth, Sharp pixels, Nearest or FSR 1), **HDR output** (off by default), **GPU**.
- **Controllers:** START and SELECT open the settings, the right stick's click locks on, **Button icons** in your
  controller's style; **Aim with the gyro** reads a controller's gyroscope.
- **Saves:** your save in `%APPDATA%\MH4U`; **Import save**, **Export save** and **Save folder** as in the app, with
  copies in `save_backups`. **Import DLC and event quests** and **DLC in every save** as in the app.
- **Discord Rich Presence**, and **Verify game files**. If the game closes because of an error, a window says what
  happened and opens the log's folder.
- **Pause in the background** stops the game while its window is minimized; **Check for updates** looks for a new
  version on GitHub once a day at most and says so at the next start; **Button images** adds your own pictures for the
  touch controls on a touchscreen PC.
- **The F1 menu is the app's:** the same pages, sections and names, with the PC's own rows (window, VSync, keyboard and
  mouse, HDR, GPU, Discord) in the places MHGU for PC has them.

### Fixes

- **The gear moved when a menu opened** and sat on other buttons: in single-screen mode it went to the screen's corner
  (and with the touch screen's corner over its side, it moved with that side's buttons). It should now stay where it is,
  or where you put it in **Customize controls and HUD**.
- **Quick items: the piece turned into a small copy of the top screen** after a few seconds, until you touched it, and
  the touch screen's corner flashed the top screen as it opened. Both are gone.
- **The menu pad didn't come up in the delivery box's window**
  ([#73](https://github.com/khorne-hub/4u-native/issues/73)): at **Deliver**, with the quantity, the hunting controls
  stayed. It comes up there now, as at the supply box.
- **The Area map moved in Customize controls and HUD left the whole map behind**
  ([#72](https://github.com/khorne-hub/4u-native/issues/72), [#75](https://github.com/khorne-hub/4u-native/issues/75),
  [#76](https://github.com/khorne-hub/4u-native/issues/76)): when the main screen shows the hunting ground's whole map,
  it now goes with the part, so the hunter's arrow no longer ends up outside it.
- **Phones whose GPU driver needs a lot of memory for very large shaders** (an Exynos 2200 closed a few seconds after
  starting): the large backup shaders are no longer built ahead of time, never two at once, and not again right after a
  session that was cut while building one. That should stop those closes (not tried on that phone).
- **A saved shader list that grew for weeks** (on an Adreno 610 it broke textures and brought the "slower path" notice):
  the list keeps its 16,384 most used shaders, and the start stops building them ahead near the phone's limit of memory
  maps. It should be gone.
- **The phone build paused "for heat" with a cool phone** (battery at 35 °C): some phones report a high thermal state
  while cool; under 40 °C of battery that reading should no longer pause the build.
- **The first loads after a long time in the background** could take much longer than usual: coming back after a minute
  or more, the app now asks Android for the game's memory back at once, so they should be as quick as usual.
- **Control profiles: profile 1 came back as the default layout** after going to another profile without saving. Leaving
  a profile should never empty it now, and the editor should ask before **Load** or **New** drop changes you haven't
  saved.
- **Insect Glaive: firing the kinsect needed a slide from R to X and back:** a single slide from R onto X should fire it
  now.
- **Gyro aim with Bow Controls Type 2** stopped in the aiming mode: it should keep turning the aim while the bow draws
  and charges.
- **Emulator-style layout:** the **Buttons on the screen** rows should now show or hide its own buttons too.
- **The touch controls vanished mid-game:** when something the phone calls a controller hides them, tapping the game a
  few times should now say which device it is and how to show them anyway.
- **The game's pictures and a texture pack's pictures showed in the phone's gallery:** a `.nomedia` in the game folder
  keeps them out.
- **Performance:** the picture conversion the game asks for every few seconds is several times faster, and the renderer
  no longer keeps a log nobody read right after each load. On weak phones the first seconds after a load should be
  smoother.
- **A phone that joined a PC's hub left the Gathering Hall after a few minutes** (the PC hosting): the game's connection
  carries everything in order, so one packet lost on the way to a far hub server held the rest back for about a second,
  and the game took that for a player who had left. On a slow link (a round trip of 150 ms or more) each packet now goes
  twice, 40 ms apart, so a single loss no longer holds the game back, and the connection no longer narrows itself on
  such links (it sometimes waited a whole round trip to send). In our tests, with a hub server made as slow and lossy as
  a far one, the phone stayed in the PC's hall; between two phones it should help too. Such a link takes about twice the
  data (some 10 to 20 KB/s each way). Everyone in the hub needs 1.0.2 for the whole fix; older versions still play with
  you as before.
- **Phones wait for a late host, as the PC does:** in a Gathering Hall, when the host has sent nothing for half a second
  (a slow hub, or a PC host that stalls for a moment), the game waits for it instead of taking it for gone and leaving
  the hall.

### New, from your suggestions

- **HUD size** (gear, **Graphics & Audio**, **Screen and HUD**): the whole HUD smaller, 60 to 100 %, changing as you
  move the value, with the quests' talk and yes / no windows.
- **Each part of the HUD can be made smaller or larger** (- / + or a pinch) **and hidden** in **Customize controls and
  HUD**.
- **Map button:** a button at the left edge shows and hides the map during a hunt (**Controls**, **Buttons on the
  screen**, **Map button**). The help also says how to have the map on the main screen: take the Map off your panels in
  Customize Panels (quest menu).
- **Weapon tree at the Smithy:** while the Smithy shows a weapon (Forge or Upgrade), a new round button (or the right
  stick's click) opens that weapon's tree, which should look like the series' trees: each weapon is its class's icon,
  read from your own copy of the game and in its rarity's colour, with its name; the ones you have (box or equipped),
  the ones before them, and the next step from each as "?". Beside the tree, the selected weapon's attack, element or
  status, affinity, defense, slots, rarity and sharpness, and what forging or upgrading it takes (materials and zenny).
  Read-only: forging stays in the Smithy. Names in the game's language. It should show in every Smithy screen with a
  weapon: tell us if it misses one. **Controls**, **Buttons on the screen**, **Weapon tree button** takes the button
  away.
- **Supply Box without the wait:** in a quest each item goes to the pouch at once, and you can take the next one right
  away (it was half a second each). The game's rules stay (room in the pouch, each item's limit), and online the host
  still hands out each item, so playing with others should work the same. Thanks to Alfonso Matador for the idea.
- **Combined buttons on any controller button:** A, B, X, Y (by their place), L, R, ZL and ZR (pressed past half way),
  START, SELECT, the D-pad, the stick clicks, Guide, the paddles and the touchpad. **Press a controller button** takes
  even one the controller's map doesn't name, as some paddles on Android. That button should then press the combined
  button instead of its own.
- **Up to 15 combined buttons, each control profile with its own:** your current ones should stay in your existing
  profiles.
- **Export and import a control profile** as a .zip (**Controls**, **Control profiles**, a profile): it should carry its
  button pictures and combined buttons, and a picture whose name is taken should come in renamed.
- **Camera on the right half only** (**Controls**, **Touch controls**, off by default): dragging should turn the camera
  only on the right half of the screen.
- **Touch editor:** a tap on the stick's centre or on the menu pad's SELECT should pick it for a picture of its own.
- **Colour presets** (**Graphics & Audio**, **Colour**, **Preset 1** to **3**): keep a colour setting and go back to it
  with **Use**; negative values are kept too.
- **FSR 1** in the **Upscale filter** (**Graphics & Audio**, off by default): the top screen scaled up with sharper
  edges where it is shown larger than its picture, with its own **FSR 1 sharpness**.
- **Your own GPU driver on any GPU** (**Graphics & Audio**, **Advanced**, **GPU driver**), at your own risk: if a driver
  doesn't start, the app should go back to the system's by itself. The log and the error screen name the driver in use.
- **HD texture packs:** their memory budget now follows the memory the phone has free (with a safety margin and a 3 GB
  ceiling), and goes down when Android asks for memory. Packs can bring **.ktx2** textures (Basis Universal ETC1S or
  UASTC, or RGBA8 / BC7) beside or instead of their .png files; on phones they take the same memory as a PNG for now.
- **Damage numbers** should also show on small monsters, and a new **Damage number style** (**Graphics & Audio**,
  **Screen and HUD**) offers **Classic**, **Outlined**, **Compact** and **Burst** (a run of hits should add up in one
  number). MHGU's **By hit** colour (weak points, hard parts, critical hits, the element) needs a change in MH4U that
  would make everyone build their code library again, so it is left for a later version.
- **Text outline** (**Graphics & Audio**, **Screen and HUD**, off by default): it should draw a thin dark outline around
  the game's letters, for text that is hard to read.
- **Sound in screen recordings** (**Graphics & Audio**, **Picture and sound**, off): for phones whose screen recorder
  records no sound of the game. It should record it from the next start.
- **Multiplayer › Wait for a player who stalls** (off by default): when another player's game stalls for a moment (a
  slow phone, the app in the background), yours waits for it instead of running ahead, so the game should be less likely
  to drop that player. Only between players of this app who turn it on; the whole room may pause for a moment. Older
  versions and emulators play with you as before.
- **The chat in a window of its own:** the chat page (gear, **Multiplayer**, **Chat**, or the chat button) opens as a
  smaller see-through window over the game with the chat alone: its header has a tab for each chat there is now, the
  gear opens the chat's options and X closes it; under it the text to say and **Send**, and the lines, the newest first,
  each on a dark strip so it reads over grass or snow. The switches, **Friends** and the other options are on the chat's
  options page. Drag its top to move it and its bottom right corner to size it; it stays where you leave it. While your
  phone's keyboard is up, the window should go to the top of the screen and be as tall as the keyboard leaves, so the
  text, **Send** and the last lines stay in sight.
- **The chat window floats over the game:** played with your fingers, and on PC with the mouse, the game goes on under
  it and the touch controls work round it. Only the window's own controls take a finger or a click (its header and tabs,
  the text and **Send**, the corner's grip); a tap on its blank part moves the stick or turns the camera. While you
  type, a tap or a click away from it closes it, and the phone's keyboard with it. A menu of the game's opening hides it
  until that menu closes, the settings button (**F1** on PC) goes to the menu, and the chat button closes it. On a phone
  with a controller in hand it stays a menu its buttons work, as before.
- **Tabs in the chat window:** Room, General, Global and Friends, only the ones there are now, each with the lines you
  haven't read (up to 99); under **Friends**, arrows go from friend to friend.
- **How see-through the chat window is:** in the chat's options, **Window background**, **Message background** and
  **Typing field background**, from 0 to 100 % in steps of 5, with - and + or a bar; the text always stays solid.
- **The lines beside the chat button:** 8 seconds, up to four, each chat in its colour (the room light blue, General
  green, Global gold, a friend pink) and each player's name in a colour of its own, in the chat window too; not yours,
  and they go when a menu opens.
- **Credits:** Credits & Licenses and the README list who contributed to the port, by name.
- **The chat button in Customize controls and HUD:** moved and sized like any other button, and kept with the control
  profile (the chat's options: **Move the chat button**).
- **The chat button in Customize controls and HUD:** moved and sized like any other button, and kept with the control
  profile (the chat's options: **Move the chat button**).
- **The menu pad, on or off:** the pad that comes up in the game's menus can be turned off under gear, **Controls**,
  **Buttons on the screen**, **Menu pad** (on as it comes); its help now says what moves the cursor without it.
- **Devices with two screens** (AYN Thor, Retroid Pocket Duo): **Graphics & Audio**, **Screen and HUD**, **Layout**,
  **On the second screen** puts the touch screen on the second display, touched there; if that display goes away your
  previous layout comes back. Off by default, and it only shows when there is a second display. Not tried on such a
  device yet: it should work, tell us how it goes.
- **Side by side**, the touch screen should keep clear of a punch hole or notch at the screen's edge.
- **Settings:** a value too long for its row should now slide along in the row you pick or touch, so it can be read
  whole.
- **Fast scaling (more FPS)** (gear, **Graphics & Audio**, off by default): scales the game's picture in a simpler way
  when the 3D resolution is not the size your screen shows it at (for example 2x on a 720-line screen): weak phones get
  many more frames a second (a Moto g06 in Normal mode at 2x: town 47 → 56 FPS, the hall 45 → 57, the field 40 → 50).
  Some colours may change very slightly.
- **The settings menu is laid out as MHGU's:** the same pages, sections, order and names in both apps. In **Screen and
  HUD**: **Field of view**, **HUD at the screen's edges**, **HUD size**, **FPS counter**, **Text outline**, then the
  **Hunting aids** section (with **Monster health bars**). **PS1 filter** comes before **Shadows**; in **Touch
  controls**, **Long press hides the controls** comes after **Floating stick**; in **Advanced**, **Frame generation**
  comes after **Clear shader cache** and the **GPU driver** section goes last; **Licenses** is under **Show the
  credits**. Two rows have MHGU's names: **Add a mod** (the .zip) and **Add cheats**. Your settings stay as they are.

## 1.0.1.1

Your code library stays valid: there's no need to build it again.

1.0.1.1 is a small update after 1.0.1: fixes for what you reported, the PS1 filter you asked for, and quick items on the
main screen.

### Fixes

- **"Gather everything in one press" closed the game** ([#71](https://github.com/khorne-hub/4u-native/issues/71)) at
  gathering points with more than one use and when carving, with the European version of the game whose code had been
  built with 1.0: that code lacked the places in the game that 1.0.1 added, and the option called a wrong one. The app
  now fills them in by itself, with no rebuild, and if one were ever missing the option would do nothing instead of
  closing the game.
- **The monster's name on the health bars** didn't show on phones: it is now read from the game's files the way the
  game reads them.
- **Bow: letting go of the shot sends the arrow to the monster by itself**, as asked for 1.0, which only worked with
  Lock-on on and with one of the game's two Bow Controls. Now it goes to the monster you locked on to or chose with
  the Target Cam, else to the nearest large monster in view, with or without Lock-on and with either Bow Controls.
  Turn the camera, or drag on Fire, away from the monster while drawing and the arrow goes where you aim. Gear,
  **Controls**, **Bow aims at the monster** (on). If your game's Bow Controls draw with R, the touch Fire button now
  draws and shoots (before, it opened the aiming mode).
- **The phone build looked stuck at 10 %** ("Translate the game's code"): parts of the translation worked for minutes
  without showing any progress. Now the percentage moves the whole way, the screen's timer keeps running, it uses a
  little less memory, and if it goes quiet its log says what it is doing every minute. If yours stopped there, update
  and tap **Go on**: it continues from where it stopped.
### New, from your suggestions

- **PS1 filter**, off by default (gear, **Graphics & Audio**, **PS1 filter**): the look of the 3D games of the late
  90s. Big sharp texture blocks, the top screen's picture on the console's own 240 lines with stronger colours and
  15-bit colour with a fine dot pattern, wobbly polygons and bending textures, and faint flickering scanlines. It
  changes no other setting, and the touch screen, the touch controls and our menus stay sharp. Thanks to Ysacaiah for
  the idea.
- **Low-end mode › Brick**, a new level below Toaster, for the weakest phones: everything Toaster does, and the 3D
  world's textures at a sixteenth of their size, drawn as big sharp blocks, so the phone reads less memory each frame.
  Brick is the one for frame rate, the PS1 filter is the one for looks, and you can use both together.
- **Show quick items**, off by default (gear, **Graphics & Audio**, **Screen and HUD**): in a quest, the touch
  screen's quick items panel also shows on the main screen, small, and a tap on an item there uses it. It hides while
  the whole touch screen shows, with a game menu open, and if your panel layout has no quick items panel. Move and
  size it in **Customize controls and HUD**. It turns on and off at once, also in the middle of a quest, and doesn't
  cost frame rate.

## 1.0.1

Your code library stays valid: there's no need to build it again.

1.0.1 fixes problems you reported after 1.0 and adds some of your suggestions. Its first fixes were also tried on our
phones (Mali-G57, Mali-G52 and Adreno 830); the rest only on a PC so far: where a line says "should", please tell us how it
goes on yours (the Discord or an issue, with the log).

- **PowerVR GE8300, GE8320 and other PowerVR Rogue GPUs:** 1.0 closed at every start after the first one: it built the
  shaders you had already seen in the background, and this GPU's driver crashes when shaders are built in two places at
  once. These GPUs go back to how 0.1.9.2 built them: one at a time, when they first show up, with nothing in the
  background. That should end the closes; the short stutter the first time an effect shows up is back to 0.1.9.2's.
  PowerVR BXM GPUs keep 1.0's way (Discord).
- **PowerVR BXM GPUs closing after about ten minutes** ([#31](https://github.com/khorne-hub/4u-native/issues/31),
  Discord): on these GPUs the top screen reaches the display through an upright copy, and drawing it began with a clear
  that never showed. The PowerVR B-Series driver ran its shader compiler for that clear on every frame and kept some
  memory each time, until Android let the app map no more (the log's map entries, about 7,000 more a minute). The copy
  no longer clears, and the picture is the same (checked on a PC, pixel by pixel). We have no PowerVR phone: please tell
  us whether the closes are gone, with the log.
- **The app closing during the phone build** (around 10 %, at "Translate the game's code"): the settings menu, open
  behind the builder, crashed while the game was in the background, and took the build with it. The menus are no longer
  drawn while the game's window is hidden, which should stop it (Discord).
- **The phone build paused as "too hot" on a cool phone:** some phones report that they are hot whatever their real
  temperature. The builder now also reads the battery's temperature (and the thermal headroom on Android 11 and newer):
  with a cool battery it goes on, more slowly, instead of pausing, and a battery at 47 °C or more still pauses it. A phone
  that is really hot pauses as before. **Share log** now includes the builder's last run (Discord).
- **"Make the library again on the PC (step 3 of the guide)":** the error screen and the **Mods** page now point to gear,
  **System**, **Game code**, **Build the game code** (the PC tool is still the other way), and the error screen has a
  **Build the game code** button: once the library is made, **Play** starts the game (Discord).
- **Whole HD texture packs** ([#56](https://github.com/khorne-hub/4u-native/issues/56)): 1.0 opened every file of the pack at the start (a long black screen) and
  read each texture on the drawing thread the first time it showed (the game nearly stopped). Now only the pack's list
  is read at the start, and two threads of their own read the textures while the game keeps running: a texture shows at
  normal quality for a moment, then turns HD. Tried on a PC with a test pack of 380 textures; a real pack should behave the
  same. HD textures still take the phone's memory.
- **Coloured bars and blocks with the bloom on Adreno 6xx GPUs with the Vulkan 1.1 driver (1.1.128)**
  ([#32](https://github.com/khorne-hub/4u-native/issues/32), Discord): the likely cause is the bloom's small passes, which started by clearing part of the picture;
  these older drivers seem to get that part's edges wrong. On Adreno GPUs with a Vulkan 1.1 driver they now load the
  picture instead (the same picture, a little more memory traffic). This should remove the bars. The bloom stays on as
  you have it. We have no such phone: please tell us whether they're gone.
- **The notch on Android 9 and 10** ([#60](https://github.com/khorne-hub/4u-native/issues/60)): the game now draws under a notch or punch hole there too, as it
  already did from Android 11, so it should fill the screen.
- **Bow with the lock-on** ([#58](https://github.com/khorne-hub/4u-native/issues/58)): with the lock-on on, a drawn bow turned the hunter to the monster on every
  frame, so the hunter could only walk straight at it. Now the hunter turns to the monster when you press **X** and when
  you shoot; while you walk with the bow drawn, the stick decides the direction. Bowguns work the same way. Not tried in
  a hunt yet.
- **The lock-on camera and flying monsters** ([#62](https://github.com/khorne-hub/4u-native/issues/62)): the camera followed a flying monster's height all the way
  up; it now tilts up only so far (about 17°, eased), so your hunter and the ground stay in view. Not tried in a hunt yet.
- **Public rooms:** when the default lobby gives no list, the note now says that players run it and it is down at times,
  or that this network blocks it, instead of asking you to check an address you never typed. Rooms by address still work
  (Discord).
- **The game behind the settings menu turned black** a few seconds after opening the menu (since 1.0, on every page and in
  the layout editor): the app let go of the game's last picture while the game waited behind the menu. It's kept now, so
  the game stays visible there. On the **Colour** page the game around the panel isn't dimmed and the panel is
  translucent, so you see each change as you make it. Tried on a Mali-G52 phone.
- **Single-screen mode on wide screens, and its plates** ([#57](https://github.com/khorne-hub/4u-native/issues/57), Discord):
  on a screen wider than 16:9, the menus our single-screen mode draws on the top screen could show a list parked at the
  side (the quest counter's). Whenever the picture is wider than the console's screen, they're now cut to its width, as
  the console cut them; on a 4:3 screen nothing changes. The touch screen's plates and the yes / no questions now go where they cover nothing: in the item and
  equipment boxes, **Confirm** and **Back** sit left of the grid, and a question (like "Sell for 500z?") goes to the bottom
  left with Yes / No above it; at the quest counter, "Select this Quest?" goes under the list with Yes / No side by side
  inside its box, clear of the quest's card; in the Guild Store, the purchase question goes to the bottom left. The canteen's page
  counter no longer covers the description, and the open-air kitchen's Cost panel is drawn in front of its paper. The
  World Map, the town map and the hunt's map stay on the touch screen, as before: they work by touch. In a full menu,
  some of its parts (the quest's card at the counter, for one) could be drawn unmoved, at the game's own size, under
  the plates: our mode had run out of room for its moves. It now asks the game for more room. Tried on a PC in English
  and Spanish at 4:3, 16:9 and 20:9, and on phones at 4:3, 20:9 and 20.5:9 (the quest counter, the item and equipment
  boxes, the canteen); the rest should look the same on a phone.
- **The area map on an expedition** ([#65](https://github.com/khorne-hub/4u-native/issues/65)): moved in the layout
  editor, the map left your arrow, the monsters' icons and some areas' ivy behind. They now move together. Tried on a
  PC.
- **The renderer uses less CPU:** the part of the drawing that runs on the processor does the same work in less time
  (the vertex programs the code library doesn't carry, the vertex cache, the pipeline lookups, and no empty submission
  for a hidden touch screen). On a Mali-G52 phone in the field the renderer's thread used about 3 % less CPU, and once
  the phone was warm and had slowed its processor, it held 59.8 FPS where it had dropped to 55.5. The picture is the
  same (145 PC screenshots, not one pixel different).
- **Charge Blade from a sprint** (Discord): with the touch controls, X + A while sprinting (a tap on the middle of the
  attack pill) did nothing with a sheathed Charge Blade since 0.1.9: the controls let go of the sprint's R, and the game
  draws the Charge Blade straight into its axe only with R + X + A. A sprint that has gone on for a moment now keeps R
  through X + A, as a controller's R held does, for every weapon (the Great Sword guards from its sheath, as with a
  controller); a sprint that has only just started still lets R go, so the Great Sword doesn't guard by accident. Tried on
  a PC; not yet in a hunt on a phone.
- **Insect Glaive: R, then sliding onto A or X, only did R** (Discord): in the emulator-style layout the sliding thumb
  wasn't followed, and in the port's own layout R was let go when the thumb reached the attacks. Sliding between buttons
  now keeps both pressed (below).
- **More in the log:** when the GPU stops answering ("device lost"), the log now says so in plain words
  ([#61](https://github.com/khorne-hub/4u-native/issues/61)).

**New in 1.0.1, from your suggestions**

- **Your picture is the whole control** (Discord): with your PNG on a control, only your PNG is drawn, without the port's
  disc, ring, letter or glow; pressed, the picture gets a little smaller and darker. Every control the editor places takes
  a picture now: the stick (base and knob apart: **For: base / knob**), both D-pads, the sprint lock, the item bar's
  arrows, the attack pill, the corner band, the menu pad, the settings, touch screen, town, lock-on and camera buttons,
  the combined buttons and every emulator-style button. Without a picture nothing changes. Before, pictures past 48
  didn't show; now up to 64 are kept, and the ones not on the screen are let go.
- **Hide the controls with a long press** (Discord): hold one finger still on an empty spot (no button there) for about
  three quarters of a second and every touch control hides, the gear too, for cutscenes or clean screenshots; do it again
  anywhere to bring them back. A camera drag, a hold on a button or a second finger never hides them, and a drag still
  turns the camera while they're hidden. On by default: gear, **Controls**, **Touch controls**, **Long-press hides the
  controls**.
- **Slide between buttons** (Discord): a thumb that slides from one button onto another keeps both pressed, as two fingers
  would: R onto A is R + A, R onto X is R + X, R onto B is R + B, and back onto R is R alone. On by default (gear,
  **Controls**, **Buttons on the screen**, **Slide between buttons: both pressed**); off, slides work as in 1.0.
- **The item bar's touch area** (Discord): in the editor, tap the item bar and use - / + (or pinch) to make the area where
  a tap uses the item and a swipe turns the bar bigger or smaller. The bar itself is the game's and keeps its size.
- **Camera smoothing** (gear, **Controls**, off by default): a drag's turn of the camera is eased in, a little behind your
  finger; the whole turn still comes.
- **Frame rate limit down to 15** (Discord): 15, 20 and 25 join the list. 15 and 20 are paced as evenly as 30 on a 60 Hz
  screen; 25 is less even. The game keeps its speed; it only draws fewer frames. The log's line each minute says the
  limit and how the frames were paced.
- **Start over in the phone builder** (Discord): after a build was cut, cancelled or failed, **Start over** deletes what
  it left (its work files and the record it goes on from), so the next **Build** starts from the beginning. It asks
  first, and keeps the downloaded tools unless you choose to delete them too. **Delete the tools** now leaves the screen
  clean, and the builder's log notes the phone's heat when a build starts and at each stage. Not tried on a phone yet.
- **Colour** (Discord): gear, **Graphics & Audio**, **Colour**, a filter of our own: hue, temperature, tint, brightness,
  contrast, saturation and gamma, all at 0 (no change) by default, and **Reset colour**. Each change shows at once while
  the menu is open; **Save** keeps it. It changes the game's picture on both screens, its HUD and menus too, never the
  touch controls or this menu. At 0 the picture is drawn exactly as before, and the filter adds no pass of its own (on a
  Mali-G57 phone the top screen's draw went from 0.255 to 0.267 ms).
- **Your own DLC** (Discord): **Import DLC and event quests** also brings the DLC you installed in Azahar or Citra, or
  your own decrypted DLC `.cia`. The app decrypts nothing. The game used installed DLC only in a save that had received
  it online, from a service that no longer exists: now the app gives every save that mark (**DLC in every save**, on by
  default, on the DLC and event quests page; a copy of your save goes to `save_backups` first). Tried with test files
  only: tell us how it goes with yours. The steps are in the README, **Import DLC and event quests**.
- **Gather everything in one press**, off by default (gear, **Gameplay**, **Gathering**): one gather at a gathering
  point (herbs, mushrooms, honey, bugs, bones, ore...) or one carve gives everything it had left at once, with the
  game's own rules: gathering and carving skills, pickaxes and bug nets that can break. It stops if the pouch fills up
  (the game's swap window shows and the rest stays in the point) or if you can't carry more of an item.
- **Two hunting aids**, included and off by default (gear, **Graphics & Audio**, **Screen and HUD**): **Monsters always
  on the map** shows the large monsters on both maps from the start of a quest, as if painted (in quests you hunt
  alone), and **Damage numbers** shows each hit's damage as a number that rises over the monster, small, medium or large
  and in the colour you pick. Both work from the game's memory: no new game code to build.
- **Monster health bar**, off by default (gear, **Graphics & Audio**, **Screen and HUD**): in a quest, a thin bar in the
  look of the app's HUD at the top right of the top screen shows each large monster's name and health with its numbers
  (fainter while it is in another area). Move and resize it in **Customize controls and HUD** (drag it; its corner
  handle, a pinch or - / +; Reset puts it back). It only reads the game, so it works in rooms too.
- **Send all to the box, the Palico's items too** (Discord, Dark_Light's idea): with **Send all to the box** on (gear,
  **Gameplay**), **Send to Item Box** at the end of a quest also sends your Palico's items and your Palicoes' at once;
  what doesn't fit stays in the list, as always. Tried on a PC.
- **HD texture packs use less memory** ([#56](https://github.com/khorne-hub/4u-native/issues/56)): the pack gets a share of the memory the app gives
  textures, by your phone's RAM; textures of areas you've left are let go after a while; and a texture that doesn't fit is
  no longer decoded over and over (on a PC with a 4 GB phone's budget, a whole test pack went from 3,903 decodes to 497).
  On a 4 GB phone with a whole 4x pack, some textures may stay the game's own rather than stutter. New: gear, **Mods &
  Cheats**, **Texture packs**, **Pack texture size: Half** (off by default) draws the pack's big textures at half their
  width and height, a quarter of the memory; it applies at the next start. Measured on a PC.
- **Frame generation** ([#59](https://github.com/khorne-hub/4u-native/issues/59); optional, off by default): gear,
  **Graphics & Audio**, **Advanced**, **Frame generation**. With the FPS limit at half your screen's refresh rate or less
  (30 on a 60 Hz screen), the app makes a picture between each two of the game's top-screen pictures, so you see 60. It's
  our own, for any GPU; the HUD is never warped, and it stays off in the game's menus, on the title, in this menu and in
  the layout editor. It adds a little input delay (about one refresh of the screen), fast camera turns can leave smears
  at the edges of the hunter and of what moves, and it costs GPU time: if the game falls behind its limit with it on, it
  pauses itself (after the third time, it stays off until the next start). Tried on a Mali-G57 handheld (the game at 30,
  60 shown, about 4 ms of GPU per made picture at 1200x720); not measured yet on Mali-G52-class phones, where it may well
  pause itself. The FPS counter shows "30 FPS (60 shown)" when it works. With it on, the app asks the screen for twice
  the FPS limit where the screen has such a rate, so on a 120 Hz screen it also works at a 60 FPS limit; the log says
  why no pictures are made and when the screen changes its refresh rate.
- **Richer logs and Share log**, for the problems we can't reproduce: the log now says much more about the phone (Android
  version, processor, memory, storage), the GPU and its driver, your options and each change, where you are in the game,
  the app going to the background, heat and memory warnings, and each minute's frame times. The log of the session
  before, which came out empty until now, is kept, two sessions back. **Share log** (gear, **System**, **Your game**,
  **Share log**) sends the last three sessions, your options (names, keys and passwords hidden), your mods, the app
  folder's file names and sizes, the builder's log and Android's warnings about the app, zipped when it's big. It never
  includes your accounts, your Wi-Fi's name, your location or your save.
- **The same save on your PC and your phone:** the README now explains near its top how to carry your save with Google
  Drive: between phones by itself, and to an emulator on a PC by hand.
- **The credits card at the start closes when you touch the screen** (Discord): it still shows at every start, but one
  tap fades it out.

- **Hubs: online with no ports to open** (asked for since MHGU got them): gear, **Multiplayer**, **Create a hub** and
  **Join a hub**. A hub server lists the hubs and carries their players, so nobody types an address or forwards a port on
  a router. The default server is the community one MHGU's players run (not this project): the same program serves both
  games and keeps
  each game's and region's hubs apart (USA with USA, Europe with Europe; Monster Hunter 4G has none). **Hub server**
  picks another, **Check hub server** says whether it answers, and the README says how to run your own. A hub works as a
  room: its hunters, its chat (the **Room** chat), a password if you like, and the game's **Local Play** in the
  Gathering Hall. **Play online with** chooses this app's hubs, Azahar and Citra rooms (as in 1.0) or both (as it comes;
  with both, a hub you create also takes Azahar and Citra players at your phone's address). Tried on our two phones and
  a PC on one Wi-Fi with a test server (two hunters in one Gathering Hall: phone with phone, and phone with PC both
  ways), and on a PC with the real server program; not yet with players far apart over the internet: tell us how it
  goes (the log has a line a minute about each hub link).

Thanks to everyone who sent logs, screenshots, videos and ideas. The phone builder is Klark231's idea.

## 1.0

Your code library stays valid: there's no need to build it again.

1.0 was tried on a PC and on our phones (Mali-G57, Mali-G52 and Adreno 830), but not every part of it on a phone: where a
line says "should", please tell us how it goes on yours (the Discord or an issue, with the log).

**New in 1.0**

- **A new settings menu:** six sections down the left, **Controls**, **Graphics & Audio**, **Gameplay**, **Multiplayer**,
  **Mods & Cheats** and **System**, with **Credits & Licenses** under them. Each section's page has its main options, and
  the rest is one level down (**Touch controls**, **Controller**, **Screen and HUD**, **Advanced**, **Join a room**...).
  Each row's explanation is behind its **?**. Your options keep their values; only their places changed: **Display** is
  now **Graphics & Audio**, **Screen and HUD**; the **Comforts** are in **Gameplay**; **Menu Options** is **System**
  (with **Your game** for the folders, **Import save**, **Export save** and **Share log**).
- **Build the game's code on the phone, no PC needed:** in the game folder screen, **Build on this phone** when the library
  is missing or from another version, and later gear, **System**, **Game code**, **Build the game code**. It builds in the
  code mod of your `mods` folder (or another, or none), downloads its tools the first time (about 100 MB: Python from
  python.org and Zig from PyPI; never anything of the game), and goes on in the background, slower when the phone is warm
  and paused when it is hot or the battery is low; a cut build goes on from where it stopped: **Go on** goes straight back
  to compiling the files still missing, without analysing and translating the game's code again (within a second on an
  RG406V; on a hot Galaxy S25 Ultra, 71 times within 0-2 s, where translating it all takes about 70 s). A broken entry
  in the compiler's cache is now emptied and compiled again instead of stopping the build (seen and fixed on the Galaxy).
  A library from a build that was cut can differ byte for byte from one made in one go, in one very large function (a
  limit of the compiler), and it runs the same. Inside the app a whole build took 32 minutes on an RG406V (Mali-G57; again
  with this release's own APK) and
  about 92 minutes on a Galaxy S25 Ultra that paused 72 times for heat; both made the same library, and the game runs Val
  Habar at 60 FPS with it. It should take about 2 hours on a low-end phone. Klark231's idea.
- **Single-screen mode of our own:** the touch screen's menus drawn on the top screen by the game itself, in every
  language, Spanish included: the title menu, quest counters and lists, the canteen, shops, Palico menus, help pages and
  yes / no questions. On by default, also when you update (gear, **Graphics & Audio**, **Screen and HUD**); with the USA
  game the touch screen starts hidden and its button brings it back for the town's map, the World Map, the keyboard and
  character creation. It stays off while a code mod is on (jM5557's mod, Heavenfall). Based on Heavenfall's single-screen
  mode, by popzol and BlitzWOLF, without its gameplay changes. Tried in English and Spanish on an RG406V and a Galaxy S25
  Ultra (title, saves, quest counter and lists, START menu, pouch, item box); the canteen and the smithy weren't reached
  on a phone yet.
- **Control profiles:** 10 slots for your touch layouts, each with everything: buttons, HUD, the FPS counter's place, held
  buttons and pictures. Each one is the port's own layout or an **emulator-style** one (A, B, X and Y in a diamond, the
  D-pad, the shoulder buttons, START and SELECT, each pressing only its own button). In the editor, **Profile**, or gear,
  **Controls**, **Control profiles**. Your layout from before is profile 1, unchanged. Designed by tabarong.
- **Buttons that stay pressed** (the editor's **Hold**), **your own pictures on the buttons** (the editor's **Picture**, or
  **Controls**, **Touch controls**, **Button images**), the **FPS counter** dragged anywhere in the editor, and a
  **floating stick**, off by default (**Controls**, **Touch controls**). Tried in the MHGU port on a phone; here they should
  work the same: tell us if something is off.
- **Chat and friends:** gear, **Multiplayer**, **Chat** and **Friends**. The **Room** chat is the room's own (Azahar's
  players read it too); **General** (MH4U) and **Global** (both ports) and private messages with friends go through public
  Nostr relays, only after you turn the online chat on, with no account and no server of ours: you are a friend code made
  on your phone. Mute and block are yours alone, and there is a limit against spam. Both chats start off: until you turn
  on **Room chat** or **Online chat**, at the top of **Chat**, there's no chat button and nothing of the chat over the game,
  and the room's own messages show as before (**Room messages over the game**). With a chat on, a chat button over the game
  shows new lines. Tested between a phone and a PC; between two phones it should work the same. tabarong's design.
- **Room passwords:** under **Join a room**, **Password**, **Generate a password** makes one, and **Share this room in the
  chat** sends the room to a friend, who joins it with one tap. Joining a room with the room chat on, a notice reminds you
  to go to the Gathering Hall's **Local Play**.
- **Crossplay with Azahar and Citra,** said plainly: the rooms are the same, everyone needs the 1.3.0 update, and a hunter
  in the room playing another game is marked (they can't reach your Gathering Hall). See **Multiplayer**, **Play with
  emulators**.
- **Effects:** gear, **Graphics & Audio**, **Effects** off leaves out the game's particle effects (hits, sparks, fire,
  breath, dust, rain), at once: faster where there are many, but the effects that warn of an attack go too.
- **HD texture packs:** the packs made for Azahar and Citra load from a `textures` folder in your game folder (PNG
  textures). Each texture takes the phone's memory: a big pack can close the game on a phone with little RAM. Tested with a
  test pack on the PC; a real pack should load the same.
- **Clear shader cache** (gear, **Graphics & Audio**, **Advanced**): for a picture that shows something wrong after a GPU
  driver update, the next start compiles them again, and a small plate says how far it is.
- **PowerVR:** when the app has to switch to its slower, safer way of showing the screens, a notice says why the frame rate
  dropped.
- **3D resolution:** its help says why there is no 55% or exact size (the picture can only be a whole number of times the
  console's screen) and that the HUD is as sharp as this resolution.
- **A keyboard and a mouse on the phone:** while both are connected, **Controls**, **Keyboard and mouse**, **Keybinds**
  changes every key, and a left click on the game's picture captures the mouse to turn the camera (Escape lets it go); a
  click on the touch screen or on a touch control is still a tap there. Tried on an RG406V with a virtual keyboard and
  mouse; a real mouse in a quest should work the same.
- **Bows and bowguns with the lock-on:** with the lock-on on, a bow's draw and a bowgun's shot turn the hunter to the
  monster followed, as in the MHGU port. It should help; not yet tried in a hunt with a monster.
- **No more double tap on the camera:** an accidental one in a fight turned the camera away. The camera button (L) still
  centres it.
- **Menus:** two options in **Buttons on the screen**: **L and R in menus** (the menu pad's tabs, on) and **D-pad in menus**
  (off: the menu pad takes its place, as before).
- **Controllers:** a controller that sends A, B, X and Y without Android listing them is added again at its first press,
  so the game reads it, as in the MHGU port; and the log lists every input device.
- **Send all to the box:** at the end of a quest, the game's **Send to Item Box** sends every reward at once; what doesn't
  fit stays in the list. Off by default: gear, **Gameplay**, **Send all to the box**. Tried in a low-rank quest on an
  RG406V. Alfonso's idea.
- **Import DLC and event quests** (gear, **Mods & Cheats**, **DLC and event quests**): bring the event quests you already
  have, from an emulator or a backup of your console. The app includes none: you bring your own, at your own risk.
- **Home screen shortcut** (gear, **System**): the game on your home screen with a picture and a name you choose.
- **Verify game files** (gear, **System**, **Your game**): reads the game and its update whole and says plainly what is
  missing, cut short, changed or from another version or region (USA 1.3.0, Europe 1.1.0, the base game alone, MH4G),
  whether the copy looks modified (a repack), whether the code library and its `.id` fit this version and come from the
  same build, which code mods are on or clash, whether the save has its extra data, and what to do. It runs in the
  background with its progress and **Cancel**, and the full list goes to the log for whoever helps you. It changes and
  downloads nothing: only checksums ship with the app.
- **Mods:** code mods that don't go together are named on the **Mods** page; the error screen says plainly when a library
  comes from another tool, from two different builds (`.so` and `.id`) or from another build of a mod; a code mod's own
  `exheader.bin` is used. Files and folders spelled with other capitals (`Data` for `data`) now replace the game's, and
  **Add a mod** finds a mod deeper inside a zip (also Luma's `luma/titles` layout). The game folder's `mods` is searched
  as deep too: a mod found there only this way is added off, and the **Mods** page says so; turn it on there.
- **Heavenfall** should now build as an optional mod you get yourself, from its 1.3.0 update route and from its web
  installer's 1.0 route. It was only tried with a stand-in we made, never with the real mod: tell us. Its layered armour
  comes with it. Export your save before you try it.
- **Cheats as the lists write them:** tabs, codes written together, comments after the codes, CTRPF notes and files with a
  UTF-8 mark load now. A cheat that writes into the game's code can be made a code mod (**Cheats**, select it, **Make a code
  mod**), built into your library.
- **The European game (1.1.0)** should work too, with its own mods and cheats (we have no European copy to try it).
  **MH4G** is recognized but not supported yet.

Thanks to tabarong for the designs of the control profiles, the chat and the room passwords, to Klark231 for the idea of
building the game's code on the phone, to popzol and BlitzWOLF for Heavenfall's single-screen mode, the base of ours,
and to Alfonso for sending all the rewards at once.

**Fixes and more**

- **Ammo with L held:** a step of the ammo or the coating with **L** held should keep the ammo you chose again (it went back
  to the one before; seen on a Moto g06 with a light bowgun, Discord).
- **Lock-on in another area:** it stays on with no monster to follow (another area, a cart to camp) and follows again once
  one is back, as in the MHGU port; the button, a controller's right stick click and the quest's end still turn it off
  (seen on a Moto g06).
- **A Lock-on button of its own:** in a quest, a tap on the new **Lock-on** button (left of the camera button, L) keeps
  the camera turning to the monster until you tap it again, as in the MHGU port. It presses none of the game's buttons,
  so holding **L** works as the game's **L** again, for example **L** + **X** / **B** to change a bowgun's ammo (Discord).
  Move it in the layout editor, or hide it: gear, **Controls**, **Buttons on the screen**, **Lock-on button**. A
  controller still locks on with the right stick's click.
- **Keyboard:** played by touch, the menu's keyboard opens with your phone's own keyboard already up, as in the MHGU port.
- **Samsung DeX** ([#40](https://github.com/khorne-hub/4u-native/issues/40)): maximizing the game's window restarted the
  game over and over. The window can now change size without a restart, which should fix it (we have no DeX device to
  try it on: please tell us).
- **Adreno 610 stuck at 0 FPS** ([#47](https://github.com/khorne-hub/4u-native/issues/47)): Adreno GPUs with older
  Vulkan 1.1 drivers show the picture the way 0.1.9 did again (0.1.9.1 had changed it for them). And if the phone's GPU
  driver stops answering, the game no longer freezes: it closes with the error screen, where you can share the log.
- **Coloured streaks on an Adreno 619** (Moto G34, Discord): the 3x minimum of the 3D resolution is back for that GPU
  with its system driver, which should remove them. **Adreno fix** turns it off.
- **PowerVR** ([#48](https://github.com/khorne-hub/4u-native/issues/48), Discord): the shaders you've already seen are
  built again in the background at the start, one at a time, as in the MHGU port, so the short stops at each new effect
  should get much rarer after your first session. A PowerVR BXM that closed at every start should start now. Older
  PowerVR GPUs that showed a black screen with sound now draw the 3D at the most their GPU can: the 3D resolution row
  says so, for example "100 % (5x) · 4x".
- **Long sessions on a PowerVR BXM** ([#31](https://github.com/khorne-hub/4u-native/issues/31)): `log.txt` now names
  what keeps growing until the game closes, and close to the system's limit the app switches to a slower but safer way of
  showing the screens. This may help; a log of a long session will tell us more.
- **HUD at the screen's edges:** the weapon gauges under the sharpness (a Charge Blade's phials, the other weapons'
  gauges), the Frenzy and a bowgun's ammo now move with the rest of the HUD (Discord).
- **More in the log:** after a crash inside the GPU driver, the thread's name and the system's own error lines (Discord);
  the performance line each minute now has the phone's temperature status and CPU speed, to tell whether a slowdown
  comes from the phone's heat ([#50](https://github.com/khorne-hub/4u-native/issues/50), Discord); and a picture shown
  for one wrong frame leaves lines in the log (Discord).
- **The library builder on PC:** its window no longer closes at once. It says when the download wasn't unzipped first,
  and always waits so you can read its last lines (Discord).
- **Pickers' titles:** the title of a window to choose from fits whole on a 4:3 screen, its diamond and **?** included:
  drawn smaller when it has to, instead of cut.
- **The gear and the game's menus:** with single-screen mode (or a code mod's) on a 4:3 screen, the settings gear waits in
  the bottom-left corner while a menu of the game's is on the top screen, instead of covering it; a gear you moved stays
  where you put it.
- **The touch buttons and the game's menus:** with single-screen mode (or a code mod's), while a menu of the game's is on
  the top screen (the item box, the pouch, a shop), a touch button with half its picture or more over it is drawn faint,
  so the whole menu reads; on a 20:9 phone the right-hand buttons covered the item box's last column. They still work as
  always, and nothing moves.
- **Import save from a PC** (Discord): a save from Azahar, Citra, Checkpoint or JKSM comes in from whatever folder you
  pick: the emulator's whole folder, its `sdmc`, the save's `data` or title folder, or the backup tool's folder. A
  European save went where the USA game never looks, so your hunter didn't show: a save from the other region (or from
  the Japanese MH4G) is now refused with a message that names both games, and so are a hunter's file cut short and one
  without its `system` file when you have no save yet. The guild cards, event quests and Palico next to an emulator's
  save come along too (they never did). After the restart a notice says what came in, and **Share log** includes the
  last import. We couldn't make the black screen after an import happen here: if you still get it, please send the log.
- **README:** the setup in short, the tool from the **Source code (zip)** of the same release as your APK, how to switch
  from a copy from another website without losing your save, more rows in *If something goes wrong*, the Lock-on
  button, and for 1.0: building the game's code on the phone, single-screen mode, play online step by step, chat and
  friends, crossplay, the event quests' import, keeping your save in the cloud with a sync app, HD packs and the new
  menu's places.

## 0.1.9.2

Your code library stays valid: there's no need to build it again.

- **Combined buttons on a controller:** each combined button can go on a controller's button (L3, R3, SELECT, Guide,
  Misc, the paddles or the touchpad): gear, **Controls**, **Controller**, **Combined buttons**, a row that shows while a
  controller is connected. A player's suggestion on Discord.
- **More in the log for slow phones** ([#43](https://github.com/khorne-hub/4u-native/issues/43)): `log.txt` now tells how
  far the game's list of shaders has got while it is being built, and how long it took, and has a performance line once a
  minute.
- **The single-screen mod** is made for the USA game in English: with the game in another language its menus overlap
  ([#30](https://github.com/khorne-hub/4u-native/issues/30)). The README says so now.

## 0.1.9.1

Your code library stays valid: there's no need to build it again.

- **Fixed the flicker with the touch screen hidden** (bright, dark or broken frames every few seconds that stopped when
  the touch screen showed) on GPUs with older graphics drivers, such as Mali-G71 and G72, and on PowerVR: the top screen
  now always reaches the display the same way there. Mali and Adreno GPUs with recent drivers are unchanged.

## 0.1.9

Your code library stays valid: there's no need to build it again.

- **Run with the stick:** push it past its edge to run, and lift your thumb on the padlock circle above it to keep running;
  touching the stick or the circle again stops. The circle moves and resizes in the layout editor. Turned off, a **Run**
  button runs while you hold it.
- **Bows and bowguns:** a tap on aim keeps the aim up until the next tap; hold and slide to aim. **Aim with the gyro**
  (off by default), with its sensitivity, turns the aim as you turn the phone.
- **Menu pad:** in the game's menus a small pad comes in under your right thumb, with L and R above it, in place of the small
  menu D-pad. Quest rewards and the Reward Box count as menus, and the hunt D-pad steps aside while the pad shows.
- **Lock-on:** the padlock by the target icon, which didn't respond, is gone; a gold ring round the icon shows the lock-on.
- **Black screen with the menu's music on some older Mali GPUs:** when the phone's graphics refuse the usual way of showing
  the picture, the app now switches to another by itself, and `log.txt` tells more about the phone's graphics.
- **Picture:** cutscenes are sharp again; textures the game rewrites are caught (no more outfits with the old pattern in
  character creation, or wrong ground and sky); long sessions use less memory for textures, so they keep loading on 3-4 GB
  phones; a steady 30 fps on phones that switch the screen to 30 Hz.
- **Other GPUs:** older Vulkan 1.1 drivers get shaders they accept; on Adreno the 3x minimum is only for drivers older than
  1.1.128, and **Adreno fix** turns it off; Adreno 610-class phones start with the light settings; PowerVR and other GPUs
  no longer draw over a picture still on the screen.
- **Save folder** (Menu Options): keep your save in a folder a sync app shares with your other devices. MHGU for Android
  can share the same folder.
- **Import save** has **Choose a folder** and finds emulators' folders by itself. An import never deletes your old save
  before the new one is in place.
- **Faster eating and drinking:** two cheats, off, as in the MHGU port. **Comforts** in Cheats, after jM5557's QOL mods:
  hold A to gather, move to skip the flex, B cancels sharpening, no time limit on rewards.
- **Playing together:** a community lobby comes set, the lobbies you type are remembered (the × removes one), and the first
  time online a notice names the server.
- **Playing alone,** the game waits while the settings or the layout editor are open.
- **GitHub and Discord buttons** beside Save open the project's page and the community's Discord (they ask first).
- **Notices:** at most once a day the app checks for a new version (**Check for updates** turns it off), and a copy that
  isn't the official one says so.
- Also: dashing and tapping the camera in a village no longer opens the single-screen mod's World Map (L and R together
  still do); a thumb landing on the stick takes the stick; the error screen's way back to the last start's mods works with
  one tap, also for a code mod the app can't load; the layout editor's panel moves and gets smaller; a 240 fps choice.

## 0.1.8

- **Fixed a strip of wrong colours along the top edge** at low 3D resolutions (Low-end mode, 50 %): the game never draws the
  top screen's first row, which showed as a whole line at 1x.

## 0.1.7

- **Fixed a black screen with "No game folder at /game"** on phones where Android gives the app no external folder (for
  example a Redmi Note 8): the game now reads its setup from the same folder the folder screen writes it to.
- **Adreno GPUs with a Vulkan 1.1 driver** (for example the Galaxy S9's Adreno 630): their driver misdraws the 3D picture
  below 720 lines (coloured bands), so there the 3D resolution is 3x at least.

## 0.1.6

- **PowerVR GPUs:** 0.1.4 played, but the next start stopped again: the GPU's shader compiler also crashed when the app built
  its saved shaders on a second thread. Now every shader is built on one thread when first needed.

## 0.1.5

- **Fixed the combined buttons page** (gear, Controls, buttons on the screen, Button 1-6): it showed nothing.

## 0.1.4

- **PowerVR GPUs** (for example the GE8300 of the Helio A22): the game stopped a few seconds after start, when the GPU's
  own shader compiler crashed on the app's largest shader. That shader is no longer built there; each picture's shaders
  are built when first needed, so a new effect may hitch once. Untested on a PowerVR phone: please report how it goes.

## 0.1.3

- **Fixed the crash at start that 0.1.2 still had on some phones whose graphics driver is Vulkan 1.1** (for example
  Mali-G57 phones with a Unisoc chip). Your code library stays valid.

## 0.1.2

- **Fixed a crash right after start on phones whose graphics driver is Vulkan 1.1** (for example some Adreno 730 phones):
  0.1.1 got past the black screen, then stopped at the first frame. Your code library stays valid.
- **Fixed the game stopping on the first start on some Android 14 phones** (for example a Moto g55): it couldn't make its
  save folders.

## 0.1.1

- **Fixed a black screen on start on Adreno 7xx phones** (for example the Snapdragon 8+ Gen 1's Adreno 730): their
  graphics driver was refused at start. Your code library stays valid: no need to build it again.

## 0.1.0

The first public version: Monster Hunter 4 Ultimate (USA, 1.3.0) recompiled to native code for Android, with your own
copy of the game.

- **Native, not emulated:** the game's code is recompiled on your PC into a library for your phone, and runs on a
  runtime of its own, with the 3DS's graphics drawn through Vulkan.
- **Your phone's resolution** by default, widescreen that matches your screen (4:3 handhelds too, no bars), and a frame
  rate limit from 30 to 240, with an optional steady frame rate.
- **Low-end mode** and **Toaster mode** for weak phones and long hunts on one charge; turned on by itself the first time on
  a weak phone.
- **Touch controls made for phones:** lock-on with the padlock (the camera follows the monster) and the target button to change monster, the item bar by tap and swipe without the D-pad, a layout of their own for
  bows and bowguns, combined buttons, and a layout editor that also moves the game's own HUD.
- **Controllers and keyboards:** the right stick as the camera, button mapping per controller, START+SELECT for the
  settings, a full keyboard layout.
- **Town actions without the touch screen:** Guild Cards, Gestures, Friends and Hunters for Hire from a list (a touch
  button in town, SELECT on a controller); what they open shows large in the middle, with a cursor for the controller.
- **Menus with your own layout:** the controls don't switch when a menu opens. A small D-pad shows only while a menu
  needs it (item boxes, shops, the quest board, the START menu…), and your buttons fade to half so the menu stays
  readable. Both can be placed, sized or turned off.
- **Item bar arrows:** a tap moves one item, holding repeats; they follow the item bar wherever you put it. Swiping still
  works.
- **Quick taps always count:** a tap on the touch screen is held until the game has seen it.
- **Credits & Licenses:** the credits when the app opens, a one-time thank-you, and a page with the credits, the legal
  notice and every license.
- **The single-screen mod** works (get it from its author; it's built into your library).
- Mods with load order and conflicts, cheats in Azahar's format, network rooms and rooms on the same Wi-Fi, save import and
  export, your own GPU driver on Adreno, an FPS counter with the temperature, and an error screen that shares the log.
- Android 9 and newer, 64-bit.

### Known

- The single-screen mod's big area map (shown after you take the Map from the supply box) can't be moved yet.
- In town, SELECT opens the town actions instead of the game's Customize Panels; set "Town actions button" to another
  button or off in Controls to get it back.
- With a power-saving game profile, some phones hold about 105-110 FPS instead of 120 in the field; 60 is steady.

### Official downloads

MH4U for Android is free. Only the links khorne-hub gives are official: if you got it anywhere else, paid for it, or it
came with ads, it isn't the official one. Check the APK's SHA-256 against the release's `.sha256` file.

## Español

## 1.3.7-g100

Dijiste "falló otra vez", y tu log nombró cada fallo. Cinco
quejas, cinco causas encontradas en el log y en el código de 1.3.6 -
las cinco arregladas, y las pruebas re-renderizadas con la geometría
REAL de tu teléfono esta vez, no la que yo había supuesto.

- **"Muy grandes" - medido, con nombre.** La línea de tu log dice
  1594x700 con single_screen: el rect de la pantalla de arriba ES la
  ventana entera, un 30% más alta que la forma de 540 px contra la que
  calibré 1.3.6. Mi "Mediano" caía en 33.6 px en tu pantalla. La
  escalera está recalibrada para tu ventana real: Chico 14 / Mediano
  18 / Grande 23 px de altura base del dígito - y la fila del tamaño
  sigue eligiéndolo.
- **"Todos los números son de tamaño fijo" - encontraste una
  regresión.** 1.3.6 TIRÓ en silencio la escala por daño que
  1.1.5-1.3.5 tenía, y todos los números salían de un tamaño. Volvió,
  multiplicada en la base: la escalera absoluta de la propia anotación
  (0.9 con 4 de daño, 0.95 con 25, 1.27 con 100, 1.62 con 400, 1.9 al
  tope) - un toque se lee chico, un Fuego de Wyvern se lee grande. La
  prueba muestra 4 / 25 / 100 / 400 de 11 a 33 px en una fila.
- **"Los números están cruzados" - dos causas, ambas mías.** Primero,
  la regla de "apilar" de 1.3.6 TELETRANSPORTABA un número hasta
  cuatro celdas arriba al nacer, y el número aparecía lejos de donde
  cayó el golpe. El teletransporte se fue: el número se queda donde
  fue su golpe. Segundo, mh4sd no tenía jitter, y una seguidilla
  sobre un punto dibujaba dígito sobre dígito. Ahora las
  seguidillas se reparten un poco por su id, como siempre hicieron
  los estilos clásicos.
- **"Los colores están rotos" - el halo se los comía.** El halo de
  1.3.6 era trazo+1.2 px al 65% de negro - una mancha oscura y gorda
  alrededor de un trazo de color de 2 px: en las escenas brillantes
  de tu teléfono un dígito dorado se leía gris. El halo es ahora un
  anillo de 1 px al 45% de negro, el trazo del cuerpo lleva más
  tinta que el anillo que lo rodea, y una parte RESISTENTE (el
  kHitHard de la anotación) por fin tiene su propio blanco frío
  apagado en vez de compartir el blanco del golpe normal - las dos
  palabras se leen como dos.
- **"Las animaciones no funcionan" - funcionaban, pero no se
  veían.** El pop de 1.3.6 (0.70 -> 1.12 en 160 ms) era chico y
  lento para leerse a 60 fps en un teléfono. Ahora 0.55 -> 1.18 en
  110 ms (un crítico a 1.32), y las marcas abren al frente - medido
  en la prueba: de 239 a 363 píxeles de tinta entre dos cuadros
  seguidos.
- **"La precisión está mal" - lo que dice el log, con honestidad.**
  Los números son la propia anotación del juego de cada golpe (nunca
  recalculada), y tu log muestra la anotación leyendo la versión
  correcta (USA v1.3.0, la de referencia - "0 de las direcciones del
  puerto" en esa versión es la línea NORMAL, no un error). Pero los
  COLORES clasifican cada golpe por líneas base que se calientan en
  tres golpes - en un monstruo fresco los primeros golpes se leen
  "blanco normal" hasta que exista la propia seguidilla de la parte,
  y un crítico marca un golpe 20% sobre la línea base de la PARTE,
  no el propio roll de afinidad del juego (el juego no lo expone).
  Si el VALOR de un número se ve mal alguna vez, prende
  `hunt_trace` en mh4u.ini: anota cada línea de la anotación
  (valor, tipo, crítico, lugar, edad) y el próximo reporte puede
  nombrar el golpe exacto.
- **También en tu log, no es un bug:** los avisos de "hook not a
  function" del 7z viejo son de una sesión 1.2.x con otro mod de
  código cargado - no de esta versión. Y el video es de antes de que
  1.3.6 existiera; muestra los números viejos de fuente sólida.

## 1.3.6-g100

Mandaste la hoja de referencia y el plano, y ahora el look es TUYO, no
el de una fuente genérica: dígitos de trazo fino dibujados como
vectores, las doce marcas de tu hoja, todas animadas, y el tamaño de
vuelta en tu mano.

- **Por qué se veía genérico, con nombre y apellido.** Los dígitos
  eran la fuente sólida del menú con otro color - "¿hay alguna
  diferencia entre los números de daño normales y esta basura?" era
  exacto. Los dígitos de tu hoja son trazos finos de contorno, puro
  wireframe. La fuente se fue del todo: cada dígito 0-9 es una polilínea
  vectorial, nítida a cualquier tamaño, con el halo oscuro de 1 px al
  65% de tu propia hoja para que los trazos finos se lean sobre nieve
  y lava. Ningún atlas de fuente participa, así que toda la clase de
  bugs de textura de glifos de 1.3.1-1.3.3 muere de raíz.
- **Los colores de tu hoja, muestreados de tu JPG** - no aproximados:
  blanco `#F3F3F3` (parte dura/resistente), dorado `#F4D04C` (punto
  débil, tu hitzone >= 45), coral `#EC7954` con corchetes de esquina
  (parte rota), línea roja `#C3484B` con destello de diamante
  (crítico positivo), línea azul `#4882C3` con muesca al centro
  (afinidad negativa), gris `#92979E` tachado (cero, y la marca de
  deflexión), ámbar `#F19135` con estallido de cartucho (daño fijo:
  cartuchos, Fuego de Wyvern, bombas), azul hielo `#8FC3EE` con
  escudo (zona Apex / barrera de anciano), el doble contorno cian
  `#76C2CD` (Dragonblight), arcos violeta `#B4A6E0` (Wystone
  frenando el Frenzy), el chevrón cian (golpe aéreo sumando
  montura), y el anillo retícula dorado (tiro en distancia crítica).
- **Cada marca se MUEVE** - tus palabras: "no pongas un png y ya".
  La línea crítica se dibuja de izquierda a derecha con el destello
  apareciendo al centro; la negativa se dibuja con su muesca; la
  tachadura barre; los corchetes se deslizan del centro a las
  esquinas; los ocho rayos del estallido vuelan y se asientan; el
  escudo entra y respira; el anillo cian respira alrededor de los
  dígitos; los arcos brillan y se apagan; el chevrón cae con rebote;
  la retícula se encoge sobre el número y se traba, con marcas en los
  cuatro puntos. Todo con el reloj del propio golpe, nunca un conteo
  de cuadros: se mantiene a cualquier FPS.
- **Qué funciona hoy y qué espera - honesto.** Vivo desde la anotación
  del juego: las palabras de parte débil/dura (dorado/blanco), daño
  fijo (ámbar + estallido), los rolls críticos positivo/negativo
  (línea roja + destello / línea azul + muesca), y el cero (gris,
  tachado). Las cinco marcas de estado - parte rota, escudo Apex,
  doble contorno de Dragonblight, arcos de Wystone, chevrón aéreo,
  distancia crítica de gunner - están dibujadas y cableadas a un campo
  de flags, pero NINGÚN lector las activa todavía: la memoria del
  juego no expone esos estados en ninguna dirección que este puerto
  conozca. El día que se lea una, su marca se enciende; ninguna te
  mentirá hasta entonces.
- **Tamaños: la escalera bajó y la fila volvió.** El Medium de 1.3.5
  era el 7.5% de los estilos clásicos - tamaño de fuente sólida - y en
  un dígito wireframe se leía "por qué tan grande". La escalera nueva
  es Chico 18 px, Mediano 26 px, Grande 33 px en tu pantalla de 540 px
  (3.4/4.8/6.2% de la pantalla): los 24-27 px de tu propia
  especificación de 1.3.4 a 1080p, escalados con honestidad. Y la fila
  de tamaño de números volvió al menú con mh4sd elegido - el tamaño
  lo eliges tú, no el mod. (La fila de color sigue oculta: el tipo de
  cada golpe colorea cada número.)
- **Visto antes de publicar.** El banco de pruebas ahora genera una
  prueba ANIMADA: el ImGui real, el código de dibujo real, tu
  geometría exacta 1332x540, los doce tipos apareciendo en secuencia a
  30 fps reales - el GIF y la hoja de los 12 tipos van adjuntos a la
  versión. Los dígitos se leyeron a máquina del render y se verificaron
  exactos (26/84/112/95/41/62/50/34/78/90/45/105); el doble contorno
  trazo-hueco-anillo se verificó contra la estructura de píxeles de tu
  propia hoja. Dos bugs de captura se encontraron y corrigieron en el
  camino (una línea de tiempo al reloj de pared que dejó morir a los
  números de viejos a mitad del GIF, y una fuga de anchos de pase que
  borró 3/4 de la tinta de la grilla un rato) - ambos hallados contando
  píxeles de la salida, ambos con nombre aquí.

## 1.3.5-g100

Los números de la 1.3.4 tenían la mitad del tamaño que debían. Medido,
asumido, arreglado - y esta vez el arreglo se VIÓ antes de publicarse.

- **Qué se rompió, en palabras llanas.** Tu especificación de "24-27
  px a 1080p" se dividió entre 1080 y luego se escaló por la altura de
  la pantalla superior - que en tu teléfono son 540 px, no 1080. El
  resultado: dígitos de **10 px de alto** en tu pantalla, la estrella
  del crítico **6x4 px**, la barra de acento un manchorro. "Súper
  pequeños", "dónde está el gráfico" - exactamente correcto. Todo lo
  demás se dibujaba, pero a un tamaño que el ojo no puede leer, lo que
  también hacía que la aparición y la subida parecieran nada.
- **Cómo lo sé.** Construí un arnés de renderizado que compila el
  ImGui real con el código de dibujado real, fabrica los ocho estados
  de golpe a edades fijas y rasteriza los cuadros a imágenes - la
  geometría exacta de tu pantalla (1332x540). El código de la 1.3.4
  renderizó números de 16x10. No más publicar código de render sin
  mirar el render.
- **El arreglo.** La escalera de tamaños ahora son fracciones de la
  altura de la pantalla superior, la constante honesta: Chico 4.8 %,
  Mediano 7.5 %, Grande 9.8 % - lo que pone a Mediano exactamente en
  el tamaño con el que estabas contento en la 1.3.2 (40 px en tu
  pantalla; tu "59 px un poco grande" era este mismo 7.5 % en una
  pantalla más alta). Renderizado: dígitos de **35 px de alto**,
  estrella de **17 px con sus rayos**, aparición **41 -> 35 -> 33 px**
  a lo largo de sus 160 ms, el crítico claramente más grande que el
  normal en el pico, el cero descansando chico sin rebote, el
  desvanecimiento una curva de verdad. El contorno escala con el
  número (4-5 px en estos tamaños) en vez de la línea de 2 px fija
  que desaparecía junto a un dígito más grande.
- **Todo lo de la reescritura de la 1.3.4 se mantiene**: dígitos por
  el propio AddText de ImGui a un tamaño por número (sin rehornados
  del atlas a mitad de animación, sin camino de textura hecho a
  mano), la aparición una escala sobre los vértices que esa llamada
  acaba de escribir, las marcas, colores y clases según tu
  especificación.
- **La hoja de pruebas** (antes/después, los mismos golpes, la misma
  pantalla) va adjunta a la publicación: proof_1.3.5.png.

## 1.3.4-g100

Los números de la 1.3.3, rotos por su propia reescritura - encontrados,
asumidos, arreglados.

- **Qué se rompió, en palabras llanas.** La 1.3.3 reemplazó el dibujado
  de texto de ImGui con sus propios quads de glifos escritos a mano, y
  ese camino tenía dos bugs. Nunca ataba la textura de la fuente, así
  que los dígitos muestreaban la equivocada - lo que llegaba a la
  pantalla eran barras de color plano, no números ("solo colores",
  "los números no funcionan"), con solo las marcas (la estrella del
  crítico, las barras de acento) dibujándose como debían. Y su pluma
  de dibujado empezaba en el CENTRO del número en vez de su esquina
  superior izquierda, así que cada número colgaba media tirada a la
  derecha y media línea por debajo del golpe ("inexactitud", "el daño
  es superficial" - un número sentado por debajo de donde cayó el
  golpe se lee como el golpe equivocado). Ambos fueron míos.
- **El arreglo, y lo que conserva.** Los dígitos ahora se dibujan por
  el propio AddText de ImGui - el mismo camino que toman los menús,
  cuya unión de textura y colocación de glifos están probadas en este
  aparato - a UN tamaño entero de píxeles durante toda la vida del
  número. La aparición es una escala sobre los vértices que esa
  llamada acaba de escribir, alrededor del centro del número, así que
  la fuente nunca le pide al atlas un tamaño nuevo a mitad de la
  animación (los rehornados por cuadro de la 1.3.1-1.3.2 - lo que
  rompía físicamente los números en combos largos - siguen fuera). El
  contorno son ocho copias de AddText a un anillo FIJO de 2 px (los
  2 px propios de la especificación a la referencia de 1080p): a 2 px
  no pueden emborronarse, y el mush del 11 % del tamaño de la 1.3.2 -
  el anillo de "png roto" - sigue fuera también.
- **Las animaciones, de vuelta y legibles.** Normal 0.70 → 1.12 → 1.0
  en 0.16 s; un crítico 0.65 → 1.25 → 1.05 → 1.0 en 0.20 s (el 1.05
  se sostiene un latido - la cuarta clave propia del crítico); un
  punto débil 0.75 → 1.12 → 1.0; un cero 0.85 → 0.95 descansando
  chico, sin rebote. Todo con cubic ease-out por el reloj, nunca por
  el conteo de cuadros. La subida son los 24-30 px de la
  especificación a 1080p sobre la vida del número; el desvanecimiento
  se mantiene lleno hasta el 70 % y se va agudo (un cero se desvanece
  sus 400 ms enteros).
- **Los tamaños, ahora los de la especificación.** 24-27 px a la
  referencia de 1080p (26 px en Mediano, escalado por la altura de la
  pantalla / 1080; Chico 0.8x, Grande 1.3x) - la mitad de lo que eran
  los tamaños del viejo "wilds", por tu "24-27px at 1080p reference
  resolution".
- **Las marcas, conservadas.** Un crítico conserva el color propio del
  número y pone la estrella rosa #FF72C5 encima; una afinidad
  negativa conserva el color y pone el acento azul debajo. Los puntos
  débiles siguen naranjas #FF9A38 con un borde más brillante de 1 px,
  el daño fijo violeta, los pasos propios del juego azules, el cero
  gris #9299A4 - el color del cuerpo es lo que fue el golpe, nunca el
  elemento.
- **La pregunta del rendimiento, respondida de tu propio registro.** La
  partida que enviaste muestra 43.9 → 51.9 → 54.5 → 57.8 FPS a lo
  largo de la caza - el mismo perfil que el registro de la 1.3.2 en
  la misma primera zona pesada (42.7 → 46.1 → 50.7). El primer minuto
  es la carga de la zona, no los números; el juego y el render se
  quedaron cada uno por debajo de 0.65 de un núcleo. Si una caza se
  lee alguna vez más lenta con los números ENCENDIDOS, activa
  Opciones > Avanzado > hunt trace y envía el registro de nuevo:
  dirá cuál de los dos es.

## 1.3.3-g100

Los números rehechos según tu especificación, la opción renombrada, el
resplandor bajado.

- **El aspecto roto - encontrado y arreglado en la raíz.** Dos bugs se
  acumulaban en cada número. Primero, el contorno se dibujaba como OCHO
  copias del número entero a desplazamientos de ~11 % de su tamaño - a
  40 px eso es un borrón de 4 px de ocho copias a medio fundir, justo lo que
  se lee como "un número png roto". Segundo, y peor: la animación de
  aparición cambiaba el TAMAÑO DE FUENTE en cada cuadro (de 1.6x a 1.0x
  pasa por ~30 tamaños por número), y cada tamaño nuevo hornea una página
  del atlas de glifos y actualiza su textura - en pleno combate, docenas de
  números, cientos de rehornados por segundo. Ese trajín es lo que "rompe
  físicamente" los números en un combo largo. Ahora: cada número se dibuja
  a UN tamaño entero de píxeles, la aparición es una escala sobre los
  propios quads del glifo (dibujados a mano, la misma matemática del bucle
  de render de ImGui), y el contorno es UNA copia escalada - un anillo
  verdadero y uniforme de 2 px que sigue la forma real del glifo. Nada se
  rehornea; nada emborrona.
- **Los colores y marcas de la especificación.** Normal: blanco cálido
  #F5F2EC. Un punto débil: naranja #FF9A38 con un borde más brillante.
  Daño fijo (cartuchos, Fuego de Wyvern, bombas): violeta. El paso propio
  del juego (veneno, explosión): azul. Daño cero: gris #9299A4, con su
  propia vida de 400 ms, sin rebote. Un crítico positivo conserva el color
  del número y pone una estrellita rosa #FF72C5 encima; una afinidad
  negativa conserva el color y pone un acento azul debajo. La marca es la
  tirada; el color del cuerpo es lo que fue el golpe. No hay color de
  elemento: el juego anota cada golpe como un número combinado, y aquí no
  se inventa ninguna división.
- **El movimiento de la especificación, todo por tiempo (nunca por
  cuadros).** Normal: 0.70 → 1.12 → 1.0 en ~0.13 s, y sube 24-30 px en
  ~0.7 s. Un crítico: 0.65 → 1.25 → 1.05 → 1.0. Un punto débil:
  0.75 → 1.12 → 1.0. Un cero: 0.85 → 0.95 y se desvanece en 400 ms. Todo
  con cubic ease-out, todo contenido: sin vibración, sin rotación, sin
  texto gigante.
- **La precisión, dicha llana.** El valor mostrado es la anotación propia
  del juego del golpe, tomada de sus contadores por región - nunca
  recalculado, nunca inventado, nunca recortado de camino a la pantalla.
  Un fallo no muestra nada (nunca se dibuja un signo de nulo para un fallo
  cualquiera); un cero genuino es su propio estado gris; la clasificación
  (parte blanda, fijo, el paso del juego) va como marcas sobre el valor
  propio del juego.
- **Renombrado: daño del sistema MH4U (mh4sd).** Tus palabras: "olvídate
  de mi wilds, renombra la opción a mh4u system damage, mh4sd". Nunca fue
  el sistema de otro juego - lee el daño propio de MH4U - así que lleva su
  propio nombre ahora. Un ajuste guardado como "wilds" se lee como mh4sd;
  nada se rompe.
- **Resplandor al 40 %.** Tu "el resplandor es muy alto, bájalo al 40 %":
  la fuerza del brillo es ahora el 40 % de lo que traía la 1.3.2 (0.072
  desde 0.18), con el umbral donde lo pediste (40 % debajo del del motor).

## 1.3.2-g100

Cuatro cosas, cada una de tus palabras.

- **El cálculo - arreglado en la raíz del contador.** El juego anota los
  golpes de cada fotograma en contadores por región y los LIMPIA cuando el
  fotograma termina; 1.2.12 los leía como un total acumulado (una diferencia
  contra el fotograma anterior), lo cual solo es correcto mientras el
  fotograma anterior era cero. Dos golpes a la misma parte en fotogramas
  consecutivos - las cuatro ráfagas del Fuego de Wyvern, los empujones de la
  lanza, el spam de espadas dobles - mostraban la DIFERENCIA entre anotaciones,
  o nada cuando dos golpes iguales se cancelaban. Eso era tu "el cálculo está
  un poco mal". La lectura ahora corre por fotograma DEL JUEGO (el contador de
  fotogramas del propio juego la controla, así que la generación de imágenes
  nunca muestra un golpe dos veces) y toma los valores frescos; la
  verificación contra la salud sigue como árbitro, así que nada puede inventar
  un número.
- **Los números - más reactivos.** El pop es más grande y más rápido: 1.6x en
  0,10 s con ease-out cúbico (antes 1.45x en 0,12 s, cuadrático) - la mayor
  parte del movimiento cae en los primeros 40 ms, que es lo que se lee como
  chispa. El desvanecido se mantiene lleno más tiempo y se va cortante (cola
  cuadrada desde el 78% de su vida), y los corchetes del crítico cierran en
  el mismo pulso (0,12 s, antes 0,15). Subida, pila y escalera de tamaños sin
  cambios.
- **Bloom - el umbral 40% más bajo, nuestro propio resplandor.** El umbral
  del motor vive dentro del propio dibujo del juego, en direcciones que este
  proyecto no adivina, así que el resplandor es de la app, dibujado en el
  mismo pase que la presentación final de las pantallas (sin pase extra, nueve
  tomas por fragmento): un anillo 3x3 de vecinos, cada uno con un umbral
  suave 40% POR DEBAJO del del motor, añadido con suavidad. Los brillos
  medios - el filo de un arma, una pared a la luz de una antorcha - ahora
  resplandecen donde el umbral del motor los dejaba oscuros. Va con la fila
  Bloom del juego: encendido con ella, apagado sin ella, en vivo en el menú.
- **Etalonaje de color - un solo etalonaje HD, nada que desplace el color.**
  Tu palabra sobre la lista vieja: "solo son colores extra que no queremos,
  queremos un aspecto más HD". ACES lavaba la saturación, Vibrante/Impacto
  bombeaba el croma, Realismo palidecía los tintes, HDR subía la exposición -
  todo fuera. HD es una curva S solo en la luma (el contraste de un panel
  moderno) con el color llevado alrededor de la nueva luma, así que ningún
  tono, ninguna saturación, ningún punto blanco se mueve. Los etalonajes
  viejos guardados se mapean a HD, así que nada se rompe. NOTA: tus filas de
  [Colour] (Saturación 16, Contraste 14) también desplazan color - para el
  aspecto HD puro, ponlas en 0 en Gráficos y audio > Color.

## 1.3.1-g100

Tu especificación, dibujada exactamente como la escribiste - y los PNG se acabaron.

- **El look, rehecho a tu especificación.** El atlas de sprites (los dígitos PNG
  y sus marcas) queda retirado entero: los números se dibujan con la fuente
  escalable propia de la app, nítidos a cualquier tamaño, y sobre ellos no se
  dibuja nada más que lo que pediste. Los colores son tus palabras, uno por
  tipo de daño: **Físico - el blanco propio del juego. Fijo - morado. Procs -
  azul** (veneno, explosión, el remate del montado). Sin rojo de elemento, y
  esta es la razón honesta: el juego anota cada golpe en sus contadores por
  región como UN número combinado - filo + elemento juntos, el mismo número
  único que todos los mods de números de daño de MH4U leen del mismo sitio.
  Un reparto del elemento existe solo dentro del cálculo del golpe, en una
  dirección de hook que este proyecto no conoce y no va a adivinar (1.2.9/
  1.2.10: una dirección adivinada fue el bucle de cuelgues). Cuando un reparto
  sea demostrable, el rojo llega; hasta entonces no se muestra ningún rojo
  falso.
- **Las marcas de crítico, tu diseño**: "usa [ ] cuando sale rojo, dos [0]
  cerrándose" - en un crítico positivo, dos corchetes DORADOS se cierran sobre
  el número en 0,15 s (ease-out cúbico, rápido al inicio y planeando al final,
  sin rebote); en un crítico negativo, una línea de menos rojo-ámbar entra
  deslizándose bajo el número. La marca es el crítico y nada más - sin estrella,
  sin signo nulo, sin destello. El pop, la subida, el desvanecido y la pila
  quedan como estaban.
- **El daño completo sin tope - confirmado con la sesión de tu log.** La ruta
  exacta lee la anotación por región del propio juego: tu slam de endgame sobre
  un Jaggi de 71 PS muestra el número real del slam, no la salud que al Jaggi
  le quedaba. El techo (anotado <= 4x la caída, con la mitad primera explicada)
  se verificó línea por línea esta ronda; nada recorta el valor en ningún punto
  del camino a la pantalla.
- **El lag - tu log, esta sesión, leído entero.** El juego hizo 42.7, luego
  46.1, luego 50.7 FPS propios a resolución 3x. Los hilos de juego y de
  render usaron cada uno menos de 0.6 núcleos - el CPU no es el muro; el GPU
  lo es, pintando imágenes 3x anchas con sombras y bloom. El generador de
  imágenes se rindió exactamente como fue diseñado y SE QUEDÓ apagado - solo
  puede duplicar lo que el juego de verdad puede producir. Ningún cambio de la
  app inventa tiempo de GPU: la palanca que existe es la fila de resolución 3D
  (100% -> 66% o 50%). A 66% el juego debería sostener 60 propios, y el
  generador se re-engancha solo (necesita el juego a la mitad de la tasa de la
  pantalla). Los números son tuyos, no míos.

## 1.3.0-g100

Los colores volvieron, y esta fue mi culpa, dicho sin rodeos. Y ahora cada registro
responde lo que un reporte pregunta.

- **Los colores y la estrella del crítico, arreglados de raíz.** 1.2.12 les dio a
  los números sus valores exactos y, al hacerlo, rompió lo que los coloreaba: la
  ruta exacta que agregué forzó cada número explicado por contadores a blanco o
  gris planos y se saltó toda la clasificación - la palabra de la parte (dorado una
  parte blanda, gris una dura), la prueba de racha plana (rojo, un disparo), la
  estrella del crítico, la escala del tamaño. Como la mayoría de los golpes son
  explicados por contadores, casi todos los números en pantalla quedaron en blanco:
  "los colores/animación no funcionan", exacto. Esta versión corre la clasificación
  COMPLETA sobre cada número exacto, el mismo código que corre la ruta de la salud:
  las líneas base de las partes se alimentan de los valores exactos (un combo a la
  cabeza construye la línea base de la cabeza y muestra dorado en cada golpe, como
  en Wilds), una racha plana sigue diciendo daño fijo en rojo, un golpe sobre la
  línea base de la parte sigue llevando la estrella, y la escala vuelve a funcionar.
  El pop, la subida, el desvanecido y la pila nunca se fueron - estaban todos en
  1.2.12, esperando clases que nunca llegaron.
- **El bloom: el código está verificado, y el registro lo dirá.** La ruta del bloom
  del motor no cambia desde 1.2.8 (la cadena propia del juego, dibujada a la
  escala interna; la fila en los ajustes es en vivo). Lo que faltaba era prueba de
  lo que corre en TU teléfono: desde esta versión, el registro dice una vez por
  sesión si el bloom del motor dibujó o estuvo apagado. Si sigue viéndose mal,
  manda log.txt y la línea ya está ahí - sin idas y vueltas, sin adivinar.
- **El lag: el arreglo está en 1.2.12, y necesita pruebas, no otro cambio.** La
  regresión fue mía en 1.2.11 (el generador olvidaba su rendición al abrir
  cualquier menú y rearmaba el dar vueltas); 1.2.12 hizo que la rendición valga
  por su misión. Si sigue lagueando en 1.2.12+: las líneas [FrameGen] de log.txt
  nombran la causa - mándalas. Y algo dicho sin rodeos: cuando el generador se
  rinde, las imágenes propias del juego corren el resto de esa misión. Eso es el
  arreglo funcionando - el teléfono no puede dibujar el juego y las imágenes
  fabricadas a la vez, y la respuesta honesta es dejar de intentarlo, no seguir
  pagando por imágenes que tira a la basura.

## 1.2.12-g100

Los valores exactos por golpe, al fin - leídos de la propia contabilidad del juego, sin ganchos,
sin rearmar la biblioteca. Y la regresión de tasa de cuadros de 1.2.11 está deshecha.

- **Los números de daño, exactos.** El propio juego anota el daño de cada golpe, por región del
  cuerpo del monstruo, en contadores que su paso de daño llena (los mismos valores que los mods
  de código abierto al estilo Wilds le entregan a su código de dibujo desde sus ganchos). Esta
  versión lee esos contadores desde el recorrido que ya lee la salud del monstruo cada cuadro, y
  muestra un número por cada región que anotó daño: el valor propio del juego, no la salud que le
  quedaba. Eso era lo que fallaba con el "26" en un Jaggi de un golpe: el camino de la salud solo
  puede mostrar la salud que el juego quitó de verdad - un Jaggi de 90 de vida muriendo a un
  golpe de 300 muestra 26 porque 26 era toda la vida que le quedaba. Los contadores tienen el
  300. El exceso ahora se muestra como se repartió; dos golpes en un mismo cuadro salen como dos
  números (las regiones los anotaron por separado); un valor que los contadores no explican cae
  al camino de la salud, igual que antes. Cada lectura se comprueba contra la propia caída de
  salud, así que un contador viciado jamás puede inventar un número.
- **La regresión de rendimiento, deshecha.** 1.2.11 hacía que el generador de cuadros olvidara
  su rendición cada vez que se abría CUALQUIER menú - los ajustes, un menú del juego, un
  mensaje - así que una misión que se había rendido con honestidad (el teléfono no puede dibujar
  el juego y las imágenes fabricadas a la vez) se rearmaba a mitad de misión y el dar vueltas
  volvía con ello. Eso era el "ahora está peor". La rendición ahora vale para la misión en la
  que se ganó; solo salir al título - un reinicio de verdad - da a la siguiente misión sus
  propias oportunidades.
- **Los límites honestos, aún:** el valor de la zona de golpe no está en estos contadores (los
  mods lo leen del registro del golpe en sus puntos de llamada), así que el dorado/gris de un
  número sigue siendo la palabra de la parte, como era; la estrella del crítico sigue necesitando
  la línea base de la parte. Y el bloom: sin cambios desde 1.2.11 - el pase propio del motor a
  su propia resolución; su costo en tasa de cuadros con el generador de imágenes es lo que la
  corrección de la rendición de arriba gobierna.

## 1.2.11-g100

Los números de daño dicen la verdad ahora, y el bloom deja de costar la tasa de cuadros que
nunca necesitó. **SIN rearmar la biblioteca de códigos: instala y juega.**

- **Qué tenían mal los números, y el arreglo:** los números salen de la salud del monstruo entre
  cuadros (la biblioteca no trae el valor por golpe - eso necesita puntos de gancho cuyas
  direcciones no volveré a adivinar, después de lo que costó la última adivinanza). Dos cosas
  los hacían sentirse mal: una baja que el propio juego toma - un tick de veneno, la explosión,
  el final de la montura - se leía como un golpe del cazador, o peor, como daño fijo: un tick de
  veneno sobre un monstruo nuevo mostraba un número "fijo" rojo en el medio del monstruo, y un
  tick sobre una pierna herida alimentaba la propia línea base de la pierna con un número que
  nunca fue de la pierna. Eso es lo que hacía que todo número se viera igual ("planos, sin
  estado, el estilo Wilds despojado"): los casi nunca variaban, así que los colores de Wilds
  (dorado una parte blanda, gris una dura) y la estrella del crítico casi no tenían nada que
  mostrar. Ahora los pasos propios del juego son su propia clase - gris, donde caigan - y los
  golpes del cazador conservan la palabra de su parte. Los colores y la estrella vuelven a
  variar; el pop, la subida, la pila y el destello nunca se fueron - no tenían en qué diferir.
- **El bloom y la tasa de cuadros:** tu registro contaba la historia entera. Con el bloom del
  motor encendido, el juego sostiene 41-54 de sus 60 - y el generador de cuadros intermedios
  seguía intentando de todos modos: una pausa de 20 s, un intento que se resbalaba de nuevo a
  los segundos, otra pausa, cada intento repitiendo sus pasadas solo para tirar la imagen. Ese
  dar vueltas es lo que se sintió como "cayó como una tonelada". El segundo resbalón ahora se
  rinde por la misión (el primero sigue siendo un aviso con 20 s de pausa), y volver al título
  da a la siguiente misión sus propias oportunidades. El aspecto del bloom no cambia: es el
  pase propio del juego, como lo dibujaba una 3DS.
- **Lo que no pude arreglar, dicho claro:** dos golpes que caen dentro de un mismo cuadro del
  juego siguen mostrándose como un número (la salud del juego se lee una vez por cuadro), y el
  valor es la salud que el juego quitó en ese cuadro, redondeado por nada - es la propia matemática
  del juego, mostrada con honestidad. Valores exactos por golpe necesitan direcciones de gancho
  reales encontradas primero en ESTE binario; no voy a entregar otra dirección que no haya
  verificado contra él.

## 1.2.10-g100

El bucle de crashes arreglado de raíz, y el creador ya no puede volver a hacerlo. **NO HACE FALTA ninguna biblioteca
de códigos nueva** - la que dejó tu último armado (las dos horas) es justo la que esta versión quiere; y si el juego
todavía se queja de la pareja, la sana él solo ahora (los detalles abajo).

- **Qué se rompió (y por qué pedía rearmar sin parar):** la 1.2.9 añadió dos puntos de gancho cuyas direcciones tomé
  del nombrado Ghidra de otro proyecto del juego - en ESTE binario toda la región alrededor de ellos es una función
  gigante, así que nunca fueron inicios de función. El armador avisó ("not a function"), los soltó, y tradujo otro
  código - lo que cambió el id de la biblioteca. La app entonces rechazó la biblioteca que su propio armador acababa
  de hacer, pidió rearmarla, y el rearmado producía el mismo desacuerdo, dos horas cada vez, para siempre. Tu registro
  tenía la historia entera (la línea "40572 functions, 32 hook points" y los dos avisos debajo). El experimento de
  daño exacto de la 1.2.9 queda fuera; los números vuelven al camino de la 1.2.8 (valores, colores y animaciones
  como en el juego que jugaste hoy a las 16:18, antes de la actualización).
- **El id de biblioteca vuelve a ser el que la 1.2.8 quería** (`51688f774b3719c6`): los dos puntos malos salieron de
  config/hooks.txt, así que las herramientas hacen la misma biblioteca que hacían antes de la 1.2.9. El .so que tu
  último armado dejó en el teléfono trae dentro exactamente ese id - el juego lo carga tal cual.
- **Si el .so y su archivo .id siguen en desacuerdo** (el estado en que dejó el bucle: un .so de un árbol, un .id de
  otro), el juego ya no los rechaza: reescribe el .id con lo que el .so dice de sí mismo (el .so es la verdad de lo
  que se construyó), lo anota, y sigue.
- **El armador no puede volver a entregar una pareja rota:** un punto de gancho que no es inicio de función es ahora
  un error fatal en los primeros minutos de un armado (no un aviso debajo de dos horas de compilar); el armador
  verifica que la biblioteca que enlaza trae de verdad el id que el archivo .id declara, antes de instalar nada; y el
  instalador comprueba la pareja una última vez. Una dirección mala cuesta minutos ahora, no una tarde.

Se instala sobre la 1.2.9-g100. Nada que rearmar: la biblioteca de tu último armado es la que esta versión ejecuta.

## 1.2.9-g100

Los números exactos (cada golpe su propio valor, directo del juego), generación de cuadros que ya no puede
quedarse apagada para siempre, y un solo cambio de modo de pantalla al arrancar en vez de tres.

- **HAZ TU BIBLIOTECA DE CÓDIGOS OTRA VEZ para esta versión** (Sistema > Tu juego > Crear biblioteca de códigos).
  Se añadieron dos puntos de gancho al propio camino de golpes del juego (config/hooks.txt), y la app solo arranca
  con una biblioteca hecha con la herramienta de esta versión. La app te lo dice al empezar el juego; sin una
  biblioteca nueva todo lo demás sigue funcionando, los números de daño por su camino antiguo (por diferencias de
  vida).
- **Los números de daño son exactos ahora.** El modo antiguo miraba la vida del monstruo y hacía aritmética: dos
  golpes de un mismo cuadro del juego se leían como un número de su suma, un tic de veneno y un golpe se leían
  igual, y cada valor era la diferencia de la vida, no el valor del golpe. La propia función de daño del juego
  (monster_hit_damage, 0x00921f74 - la misma que el mod de números de daño de m4-mods engancha en la consola) está
  envuelta ahora: su propio argumento trae el daño final del golpe, el número exacto que el juego aplicó, cada
  golpe su propio número en el momento en que cae. El daño de estados (veneno, explosión, el remate de la
  montura - el paso de daño, 0x00920104) se muestra en el gris propio del mod, sobre el cuerpo del monstruo. Los
  colores Wilds, el pop, el alza, el desvanecer y la pila están en la capa de la app y sin cambios; lo que cambió
  es el valor y la cuenta: lo que ves es lo que el juego aplicó.
- **La generación de cuadros ya no puede quedarse apagada para siempre.** Tu registro contó la historia entera:
  en la pantalla del título el veredicto dijo "sin cuadros" y bajó el panel de 120 a 60 Hz; de vuelta en el juego
  el límite de 60 FPS ya no dividía los 60 Hz del panel, la compuerta de "la mitad de la tasa de refresco o
  menos" rechazó cada cuadro (2950 de 2950 en el último minuto del registro), y el voto para subir necesitaba
  cuadros haciéndose - justo lo que la compuerta rechazaba. La generación quedó apagada toda la sesión. Ahora el
  panel se mantiene al doble del límite de FPS siempre que el ajuste esté prendido (una pantalla de título, un
  menú, una carga - ninguno lo baja), y solo el abandono (la tercera vez que el juego se queda atrás con los
  cuadros hechos, un teléfono que de verdad no puede) lo baja otra vez. El aleteo 120/60/120 de cada arranque
  también está arreglado: el estado guardado de la generación llega al selector de pantalla junto con el límite
  de FPS, antes de que exista la ventana, así que el panel cae en 120 Hz una vez, no pasando por 60.
- **El tironeo con caídas de cuadros**: el pacing de la 1.2.7 (solo fracciones enteras, las caídas tan cortas
  como los cuadros que las hicieron) no cambia - con el panel ahora firme a 120 Hz y los cuadros hechos fluyendo
  de verdad (no bloqueados), un cuadro del juego que cae es una imagen de 25 ms entre dos hechas de 8 ms, no
  judder puro a 60. La tasa estable (el interruptor) sigue nivelando un teléfono que no puede con su límite.

Se instala sobre la 1.2.8-g100. El cambio de biblioteca de arriba es lo único que hay que hacer a mano.

## 1.2.8-g100

El bloom dibujado como lo dibuja el build de khorne, y la estrella de los números Wilds donde el mod la pone.

- **El bloom: el look propio del build de khorne, al fin.** La palabra del jugador fue clara - el resplandor
  del build de khorne se ve bien, el nuestro no desde la 1.2.4 - y la historia de este fork lo explica: la
  cadena de bloom angosta a 1x (los buffers del bloom del motor forzados a la resolución propia de la 3DS,
  sus tiles llevados a la imagen de la escena por un dibujo escalado) es un experimento de este fork, dos
  transportes probados (el blit de la 1.2.4, el fragmento que muestrea de la 1.2.6), y en el Mali de su
  teléfono ninguno se ve bien. El build upstream (khorne-hub) dibuja la cadena del motor a la escala interna
  y su resplandor se ve bien. Así que eso es lo que sale ahora: la cadena angosta APAGADA por defecto, el
  bloom del motor dibujado exactamente como lo hace el upstream, y el experimento queda opt-in
  (MH4N_NARROW_BLOOM=1 en el env= de launch.txt) para el driver que lo tome. Nada más cambió en el
  renderer: la misma cadena, el mismo coste que la 1.2.3 y la del build de khorne.
- **La estrella de los números Wilds, el ancla propia del mod.** Leída del código fuente del propio mod (su
  damage_numbers.c y su curación): el centro de la estrella va 0.45 celdas de dígito POR ENCIMA del centro
  de los dígitos - tangente a la esquina superior izquierda del primer dígito, clara del cuerpo del dígito -
  con el offset del ancla medido en el mismo cuadro en que los dígitos se dibujan (el pop lleva el grupo
  entero junto, como el grupo del layout del mod escala a sus hijos). La 1.2.6 tenía el signo del offset
  volteado: el borde inferior de la estrella se sentaba en la línea central de los dígitos, una mancha rosa
  sobre el número en vez de un destello en su esquina. Un signo, todo el cuadro. Y la estrella ahora se
  muestra solo donde el mod la muestra: un golpe crítico de un cazador (un número fijo - un obús, una bomba -
  no tiene palabra de crítico y no dibuja ninguna).
- El resto de los números Wilds se revisó contra el código del mod y ya coincidía: el avance de 0.7 celdas,
  el pop de 1.45 en 0.12 s, el alza de 16 unidades, el desvanecer desde el 70 %, la pila (radio 14
  unidades, 0.35 s, 1.05 celdas por escalón, cuatro a lo más), los colores (blanco un golpe normal, oro una
  parte blanda, gris un rebote), los propios sprites de los dígitos.

Se instala sobre la 1.2.7-g100. Tu biblioteca de códigos sigue válida.

## 1.2.7-g100

El crash encontrado y arreglado, la generación de frames haciendo fotos de verdad en los paneles de 120 Hz, y
la verdad sobre lo "roto" de la 1.2.6.

- **El crash, nuestro, encontrado en el log del X6882 y arreglado.** Cada sesión moría a los ~3 minutos:
  SIGSEGV, pc 0, dentro de la respuesta de puntualidad del presentador. El anillo de buffers enviados hace poco
  se recorre una vez por present; su guarda sostenía el puntero de función de los timestamps arriba del bucle -
  pero el camino de fallo dentro del bucle pone ese puntero a null (tras 8 consultas seguidas fallando, que en
  ese driver Mali es cada frame: EGL_BAD_ACCESS, 268 por sesión), y la siguiente entrada del bucle releyó el
  global y lo llamó: una llamada a null. El desensamblado del libmain.so lanzado lo mostró exacto (blr x8 en
  present_pacing_before_present+0x288, x8 re cargado de la casilla que el camino de fallo acababa de poner a
  cero). El bucle ahora termina el recorrido cuando suelta la respuesta, y la llamada re-comprueba el puntero
  en el último momento. La 1.2.5 llevaba el mismo bicho y escapó solo porque las otras ediciones de la 1.2.6
  cambiaron las elecciones de registros del compilador - la relectura convirtió una trampa latente en una
  segura.
- **La generación de frames, haciendo fotos de verdad en los paneles de 120 Hz.** En el X6882 el panel votó
  120 Hz para la generación y el juego se agarró a su VBlank - y sus frames tardaban 1 y 2 VBlanks por turnos,
  una cuenta que no hace número entero de los periodos de la pantalla, así que el presentador dejó cada buffer
  sin ritmo ("cada foto mostrada al estar lista") y el generador, que lee esa cadencia (2 o más vsyncs por
  frame) para decidir si hace fotos, no hizo ni una: 0 de 2950 en el minuto del log, "no a la mitad de la tasa
  de refresco o menos" siendo 60 justo la mitad de 120. Las caídas de un juego atado a la GPU se leían entonces
  como temblor crudo en el panel de 120 Hz. El presentador ahora cae a la cadencia del tope cuando la cuenta
  de VBlanks no hace número entero: 2 vsyncs por frame a un tope de 60 en 120 Hz, el generador hace sus fotos,
  y las caídas se suavizan en vez de doblarse. (Sigue soltando por sí mismo cuando la GPU no aguanta el juego
  más las fotos hechas.)
- **La cadencia medida, solo fracciones enteras.** La puerta de la 1.2.6 engranaba una cadencia medida a un
  cuarto bajo el refresco - pero su rama fraccional (2 y 3 vsyncs por turnos a un medido de 45 a 54 de un tope
  de 60 en 120 Hz) reemplazaba la rejilla firme del tope por una alternación que las fotos hechas luego
  perseguían. Una tasa medida ahora toma la cadencia solo cuando de verdad es fracción entera del refresco (30
  de 60, 40 de 120); cualquier otra deja la cadencia del tope - o "mostrada al estar lista" - tal como está.
- **El bloom: igual, y el informe de la 1.2.6 explicado.** El log del X6882 muestra que la cadena 1x angosta
  corrió limpia - el dibujo de tiles escalados hizo su pipeline, ni un error, el coste por frame igual al de la
  cadena a escala interna - mientras la app moría en pleno resplandor por el crash de arriba, dos veces seguidas.
  "Roto" era obra del crash, y el crash está arreglado. El dibujo escalado ahora también dice claramente en el
  log que hizo su pipeline ("the scaled tile draw made..."), así el próximo log cuenta qué transporte llevaron
  los tiles del resplandor; MH4N_NARROW_BLOOM=0 en el env= de launch.txt sigue apagando la cadena 1x para un
  A/B contra la cadena a escala interna de la 1.2.5.
- Los números de daño son los de la 1.2.6, sin cambios: la geometría del propio mod (la celda de 11.25 de 240,
  el avance de 0.7 de celda, la pila, la estrella en la esquina superior izquierda del número). Su sesión "no
  funcionan como deben" es la del crash; si en la 1.2.7 siguen viéndose mal, manda el log y una captura de un
  golpe - los contadores del renderer del log y la imagen juntos dicen qué parte del dibujo perseguir.

Se instala sobre la 1.2.6-g100. Tu biblioteca de códigos sigue válida.

## 1.2.6-g100

El bloom fluido y sin fugas, los números con la geometría exacta del mod, y las caídas de fps ya no se leen
como lag.

- **El bloom: los buffers 1x de vuelta, dibujados por un shader y no por un blit.** La cadena de bloom del
  propio motor dibuja sus buffers angostos (64, 32 y 16 de ancho dentro del destino ancho de la escena) al
  1x de la 3DS otra vez - la novena parte de los píxeles a 3x, que era lo que hacía laggy activar el bloom:
  la cadena pagaba los píxeles de la escala interna en cada pase. Los tiles llegan ahora a la imagen de la
  escena por un fragmento que muestrea linealmente (el mismo camino de código que toma cualquier otro dibujo
  escalado del renderer), no el vkCmdBlitImage lineal escalado de 1.2.4 que el driver del teléfono manejaba
  mal - ese blit era la fuga y el glitch, y se acabó. Si el dibujo no se puede crear, el blit queda de
  respaldo; `MH4N_NARROW_BLOOM=0` en el env= de launch.txt apaga todo esto como lo traía la 1.2.5.
- **Los números de daño: el tamaño, espaciado, pila y estrella del propio mod.** El estilo Wilds es ahora la
  geometría del layout de m4-mods, no una aproximación: la celda de un dígito son las 11.25 unidades de
  layout curadas de las 240 de la pantalla (el 4.7 % en mediano - el de 1.2.5 era 6.4 %, "todavía muy
  grande"), los dígitos avanzan 0.7 de la celda con sus destellos superpuestos como los dibuja el atlas (el
  1.2.5 multiplicaba el aspecto de la celda otra vez y los apretaba como texto - "se ve como texto plano"),
  y la luminancia gris de los sprites se pliega al alfa para que el tinte siga siendo oro, blanco o gris
  puro a cualquier tamaño, sin fleco negro en los bordes. Lo inventado se acabó: ni escalera por el daño, ni
  tamaño propio del crítico, ni sacudida horizontal - el mod no tiene nada de eso; un número, un tamaño. La
  pila que trae el tuning se dibuja al fin (un número a menos de 14 unidades de layout de otro más joven que
  0.35 s sube 1.05 celdas por cada uno, hasta cuatro - un combo en una parte se lee como columna que
  sube), y la estrella del crítico destella en la esquina superior izquierda del número donde el mod la
  ancla (3.0 celdas de ancho, su núcleo brillante de 0.6 cuadrado), no bajo su centro.
- **Las caídas de fps ya no se duplican en temblor.** Un juego sosteniendo 45 a 58 de un tope de 60 es un
  juego con caídas de fps, no uno que no puede con su tope - pero la cadencia medida del presentador lo
  trataba como tal, reteniendo cada buffer el tiempo entero de su casilla: la llegada despareja de las
  caídas repartida en más vsyncs se leía como temblor encima de ellas, el doble de lag que el "se muestra al
  estar listo" de la build khorne. La cadencia ahora solo entra cuando el juego corre a un cuarto bajo la
  tasa de refresco o peor (30 de 60, 40 de 120); por encima, cada imagen se muestra apenas está lista, y el
  margen de presentación nunca pasa de un vsync. Las caídas duran lo que duraron los frames que las hicieron,
  y el input responde antes.
- Los demás estilos (Clásico, Contorneado, Compacto, Ráfaga) quedan intactos, y los gradados de color de la
  1.2.5 quedan como se lanzaron.

Se instala sobre la 1.2.5-g100. Tu biblioteca de códigos sigue válida.

## 1.2.0-g100

La 1.0.2.6 del desarrollador original, fusionada con la nuestra - y el arreglo de verdad para la fila de
Brillo del bloom.

- **La 1.0.2.6 del original está dentro.** La vida de los monstruos según los cazadores de la misión del
  Gathering Hall (en el hall de otro, los valores de su anfitrión para todos), misiones de la Caravana en
  el Gathering Hall con L / R en el mostrador, monstruos chicos sincronizados, Mipmaps, las filas del MHXX
  (Pasto; Saltar escenas con A; Comer y beber más rápido), menos trabajo para el renderer, y los arreglos
  (Esperar al final espera a todos los de esta app; el nuevo servidor de hubs predeterminado; carpetas de
  la PC con letras que no son del inglés).
- **Brillo del bloom, el arreglo al fin.** La fila nunca funcionó como debía: escribía su porcentaje (100)
  donde el puerto lee una escala (1,00), así que todo valor quedaba en el tope (2,00: el doble de brillo)
  o nunca llegaba al renderer - sólo podía duplicar el resplandor, nunca atenuarlo. Ahora escribe la escala
  que el puerto lee (un ini viejo con el porcentaje se entiende igual), y el resplandor bajo el menú abierto
  sigue la fila al momento, como siempre debió ser.
- Lo propio de la fusión: el filtrado anisotrópico y los Mipmaps quedan los dos (las dos filas juntas bajo
  Gráficos y audio), y la cadencia de cuadros, los arreglos de FSR 1, el SGSR 1, los números de daño estilo
  Wilds y el brillo del bloom van encima del trabajo del renderer del original sin cambios.

Se instala encima de la 1.1.9-g100. **Crea tu librería de código de nuevo** - la 1.0.2.6 del original
necesita una nueva (los monstruos chicos se sincronizan en línea), y esta versión está construida sobre ella.
## 1.1

Se instala encima de la 1.0.2.7. **No hace falta volver a crear el código del juego.**

La 1.1 trae las sugerencias elegidas de #mh-suggestions y los arreglos de lo que reportaron en #mh-bug-reports después de
la 1.0.2.7. La librería de código es la misma de la 1.0.2.6 y la 1.0.2.7. En el teléfono, instálala encima de la app que
tienes: tu partida, tus ajustes, tus perfiles de controles y tu librería quedan como están. En PC, descomprime
`MH4U-PC-1.1.zip` encima de tu carpeta del MH4U: el código del juego que creaste sigue sirviendo, y tu partida queda en
`%APPDATA%\MH4U`.

### Nuevo: controles

- **Una imagen en cada botón:** las pestañas del pad del menú (L y R) y SELECT también llevan imagen, y el editor mueve
  y cambia el tamaño de las pestañas y de SELECT por separado.
- **Juegos de imágenes, por nombre y por arma:** una imagen con el nombre de un botón va sola a ese botón al agregarla:
  `<botón>.png`, como `attack.png`, `dodge.png`, `guard.png`, `sheathe.png`, `stick.png`, `stick_knob.png`,
  `menupad.png`, `ml.png` o `combo1.png` (la ventana **Imagen** del editor dice el nombre de cada botón). Con un arma
  adelante, `<arma>-<botón>.png`, se ve solo con esa arma en la mano: `gs`, `ls`, `sns`, `db`, `hammer`, `hh`, `lance`,
  `gl`, `sa`, `cb`, `ig`, `lbg`, `hbg`, `bow` (por ejemplo `gs-attack.png`, `bow-fire.png`). En Android la pantalla de
  imágenes agrega una carpeta entera de una vez; en PC eliges varios archivos. Los nombres son los mismos en los ports
  de MHGU, MHXX, MH4U y MH3U, así un juego se puede compartir; exporta un perfil para compartirlo con sus imágenes.
- **Letras sobre una imagen:** **Letras** de cada botón (en la ventana **Imagen**) dibuja sus letras, como "A+X", sobre
  tu imagen.
- **Perfiles de controles con nombre:** la página de un perfil tiene **Nombre**, y el nombre se ve en las listas (Arco,
  Lanza, Emulador...).
- **Botón de correr solo** (engranaje, **Controles**, **Botones en la pantalla**, viene apagado): un toque arranca una
  carrera que sigue sola; otro toque, la palanca, el arma o un menú la terminan.
- **ZR abre el chat en los pueblos:** la ZR táctil en un pueblo abre el chat con el teclado, para escribir una línea en
  el acto. En una misión sigue siendo la patada.
- **El pad del menú con la opacidad de los controles:** en el modo de pantalla única, el pad del menú y sus pestañas se
  dibujaban con un tercio de la fuerza sobre los menús del juego, y costaba verlos.
- **Confirmar y Volver en menús** (engranaje, **Controles**, **Botones en la pantalla**, viene activado): con un menú
  del juego abierto y la pantalla táctil oculta, dos placas, **Volver (B)** y **Confirmar (A)**. No salen donde la
  pantalla ya tiene esos botones; con la pantalla única de este port van abajo a la izquierda, junto a su línea de ayuda.

### Nuevo: gráficos

- **SGSR 1** en el **Filtro de escalado** (engranaje, **Gráficos y audio**): Snapdragon Game Super Resolution 1 agranda
  la pantalla de arriba en una sola pasada, más liviano que FSR 1, en cualquier GPU. **Nitidez de SGSR 1** elige qué
  tan nítidos quedan los bordes (80 % de fábrica). En el teléfono el filtro también tiene **Píxeles nítidos**, como en
  PC.
- **Resolución 3D por encima de la pantalla:** 125, 150 y 200 % (supersampling), en rojo y con un aviso: más GPU y
  memoria; puede bajar los FPS, calentar el teléfono o cerrar el juego, bajo tu responsabilidad.
- **Viñeta** (engranaje, **Gráficos y audio**, **Color**, viene apagada): las esquinas de la pantalla de arriba más
  oscuras, de 0 a 100. Nunca sobre la pantalla táctil ni el menú de la app.
- **Límite de calor** (Android; engranaje, **Gráficos y audio**, y en la pantalla de creación, el mismo ajuste):
  **Normal**, como viene, para teléfonos, o **Alto (ventilador)**, con un aviso, solo para equipos con ventilador como
  las consolas portátiles. Con Alto el juego no manda sus hilos a los núcleos de ahorro y sube los relojes antes, y la
  creación en el teléfono aguanta un escalón de calor más y pausa con la batería a 52 °C en vez de 47 °C. En un
  teléfono sin ventilador puede calentarse demasiado y gastar la batería más rápido.
- **Tamaño del contador de FPS:** Chico, Mediano (como viene) o Grande, como en el port de MHGU.

### Nuevo: ayudas de caza, en línea, tus archivos

- **Árbol de armas: mostrar lo que sigue** (engranaje, **Gráficos y audio**, **Pantalla y HUD**, **Ayudas de caza**,
  viene apagado): el árbol de armas nombra cada mejora de la línea, con sus datos y materiales, en vez de un "?"
  después del paso siguiente.
- **Invitar desde el chat:** las opciones del chat (su engranaje) tienen **Invitar a esta sala**, y tus amigos entran
  con un toque. **Entrar a esta sala** sale solo en las líneas de este juego, y el chat nombra los juegos igual en
  los cuatro ports.
- **Una pregunta por los mods antes de jugar en línea** (engranaje, **Multijugador**, **Avisar de los mods**, viene
  activado): una vez por sesión, antes de entrar o crear una sala o un hub, nombra los mods y trucos que tienes activos
  (los demás cazadores ven lo que cambian): **Apagar los trucos y seguir**, **Seguir con ellos** o **Cancelar**. Nunca
  te impide jugar en línea.
- **La ventana del chat** cambia de tamaño desde cualquiera de las dos esquinas de abajo, cada una del tamaño de un
  pulgar.
- **Copia de tu partida** (Android): en el primer arranque después de instalar o actualizar, y una vez por día mientras
  tu partida está en la carpeta propia de la app (desinstalar la borra), una copia va a `Documents/MH4U/backups` (sin
  acceso a esa carpeta, a `save_backups` de la app). Se guardan las últimas 5 de cada tipo.
- **Carpeta visible** (Android; en la pantalla de creación): `Documents/MH4U`, o una carpeta que elijas, guarda las
  descargas del creador (`tools`: Python y Zig no se vuelven a bajar después de **Borrar las herramientas**, de
  reinstalar, o en otro teléfono con una copia de la carpeta), copias de los registros (`logs`) y las copias de tu
  partida (`backups`). Android/data no se puede abrir en la mayoría de los teléfonos; esta carpeta se abre con
  cualquier administrador de archivos. Necesita acceso a todos los archivos (Android 11 o más nuevo) o el permiso de
  almacenamiento (Android 10 o más viejo); sin él todo queda en la carpeta de la app, como antes.

### Arreglado

- **El teclado del teléfono cerraba el juego en Android 10 y 11** (el chat, el nombre de un hub local, el nombre del
  personaje): la primera tecla llamaba a algo que Android tiene recién desde la 12. A confirmar en esos teléfonos.
- **Mapear un mando:** mientras se mapeaba, la A del mando hacía de Volver y la B elegía Omitir. El menú ya no lee el
  mando que estás mapeando.
- **30 FPS se sentía entrecortado en Android 12 o más nuevo:** la app le pedía 30 Hz a la pantalla, y algunos teléfonos
  pasaban de 30 a 60 Hz cada tanto. Ahora nunca pide menos de 60 Hz, como el modo de pantalla que elige la app.
- **Adreno 610 más lenta desde la 1.0.2.7 (30 → 20 FPS):** el piso de 3x de la Corrección de Adreno se aplica solo con
  sus drivers V@05xx, donde se perdía la GPU; con un driver más nuevo (V@0615) la resolución 3D es la que eliges. El
  registro dice el driver.
- **En línea, Sincronizar monstruos chicos:** cada monstruo pequeño recupera su estado cuando sales caminando de una
  zona, de 5 a 35 cuadros antes de que el juego los suelte (antes, al cambiar la zona, que podía ser tarde). A confirmar
  por quienes todavía veían el cierre en línea.
- **Pantalla única, un cierre en una cacería** ("interpreting 005DEB68 ... not recompiled code", issues #114 y #115): la
  pantalla única llamaba a una función del juego que una librería de código puede no tener. Ahora solo llama a las que
  la librería tiene, y el registro lo dice.
- **La pantalla de creación y los avisos:** el texto de un botón ya no se corta; el botón crece con él.

## 1.0.2.7

La 1.0.2.7 arregla lo que reportaron en #mh-bug-reports después de la 1.0.2.6. **No hace falta volver a crear el código
del juego:** la librería de código es la misma de la 1.0.2.6. En el teléfono, instálala encima de la app que tienes: tu
partida, tus ajustes, tus perfiles de controles y tu librería quedan como están. En PC, descomprime
`MH4U-PC-1.0.2.7.zip` encima de tu carpeta del MH4U: el código del juego que creaste para la 1.0.2.6 sigue sirviendo, y
tu partida queda en `%APPDATA%\MH4U`.


### Arreglado

- **En línea, un cierre al cambiar de zona con Sincronizar monstruos chicos activado:** la sincronización dejaba sus
  marcas en los monstruos chicos de la zona de la que salías, y el juego podía cerrarse al descargarlos. Ahora solo se
  sincronizan los monstruos chicos de tu propia zona, solo mientras hay otro cazador ahí, y cada uno recupera su estado
  apenas sales. Sincronizar monstruos chicos sigue activado como viene.
- **Pantalla única con la táctil oculta se sentía trabada:** en una misión, la app a veces tomaba una imagen de la
  pantalla de arriba por una de la táctil oculta y la dejaba afuera, así que más o menos 1 cuadro de cada 4 repetía el
  anterior. Ahora esas imágenes se dibujan: a 30 FPS los tirones largos (de más de 50 ms) son de 2 a 4 veces menos, tan
  parejo como con la táctil a la vista.
- **El contador de FPS dice las imágenes que ves:** cuando llegan a la pantalla menos de las que hace el juego, muestra
  las dos cosas, por ejemplo "30 FPS (21 mostrados)".
- **Adreno 618 y Adreno 610 con el driver del sistema (Vulkan 1.1):** el 618 dibujaba barras y bloques de colores sobre
  la imagen 3D con una resolución 3D baja (#112), y los 610 se cerraban por GPU perdida, casi siempre a 1x o 2x. Ahora
  los dos tienen el piso de 3x de la Corrección de Adreno, como el 619. En el 610 cuesta algo de velocidad: si tu
  teléfono no muestra barras y no se cierra, puedes apagarla (engranaje, **Gráficos y audio**, **Avanzado**,
  **Corrección de Adreno**: No). Un driver propio (Turnip) no cambia.
- **PowerVR GM9446, pantalla negra con sonido:** sus búferes de imagen compartidos llegaban vacíos, así que ahora las
  pantallas llegan a la pantalla del teléfono como píxeles leídos. A confirmar por quienes tienen esa GPU.
- **Huawei Maleoon 910, un cierre mientras se arman los gráficos:** su compilador cerraba el juego al armar varios
  gráficos a la vez; ahora se arman de a uno, como en PowerVR.
- **Un menú que titilaba o mostraba una imagen vieja:** un menú que cambia pocos bytes de lo que dibuja (las
  estadísticas del arma, por ejemplo) podía pasar sin que se notara el cambio. Ahora las piezas chicas se comparan
  enteras.
- **Hubs con datos móviles:** el nombre del servidor de hubs se busca con tiempo límite (si no responde, se usa la última
  dirección que anduvo), se prueban todas las direcciones, un intento fallido se repite a los 5, 10 y 20 segundos y
  después cada 30, y el registro dice por qué falló.
- **Crear en este teléfono y el calor:** un teléfono caliente ahora crea más despacio (menos trabajos a la vez) en vez de
  pausar para siempre. Solo pausa con la batería a 47 °C, hasta 5 minutos, y **Seguir igual** sigue en el acto. Si
  Android detiene la app durante la creación, vuelve a empezar sola (hasta 3 veces), y al abrir la app de nuevo.
- **Lo que escribes no va al registro:** mientras escribes, el registro ya no anota las teclas, y nunca letras, números ni
  signos.
- **Las barras del sistema se vuelven a ocultar después de una notificación,** en los teléfonos donde quedaban a la vista:
  cuando el juego recupera el foco, o en 3 segundos como mucho (no en ventana ni en pantalla dividida).
- **Mandos:** uno que se llama "Consumer Control" pero tiene sticks y ABXY cuenta como mando, y un mando en modo teclado
  se avisa.
- **Quitar un mando mientras juegas ya no cierra el juego.**
- **Táctil, deslizar de R a X:** la espera después de R ahora alcanza (700 ms) para el kinsecto de la Glaive insecto, y
  solo con la Glaive insecto: con cualquier otra arma, deslizar desde R aprieta el botón siguiente en el acto.
- **Táctil, las flechas de la barra de objetos** traen cada una el objeto de su lado (estaban al revés).
- **Táctil, R mientras corres:** un control que aprieta R mientras la carrera del stick lo mantiene llega al juego como
  una pulsación nueva.
- **Árbol de armas de la herrería, Mejorar:** el arma que se muestra es la que la herrería tiene elegida.
- **Mover el HUD:** las barras de vida de los monstruos se arrastran desde donde se dibujan.
- **Archivos del juego:** una copia cifrada o cortada se avisa antes de crear, con qué hacer, y una librería hecha para
  otro juego, versión o actualización lo dice.
- **PC:** en Proton o Wine (Steam Deck, Linux) el creador del código del juego corre desde una carpeta propia y dice
  claro cuando no puede correr; donde el sistema no tiene la espera del refresco vertical, el ritmo sigue la frecuencia
  del monitor; y una ventana que queda negra un minuto pasa a mostrar la imagen de otra forma.
- **Pantalla única:** la Información del jugador se ve chica arriba a la izquierda, y el panel de intercambio del Wycoon
  entero (a confirmar).
- **Imagen ancha, la herrería:** debajo de la lista de una tienda la imagen 3D mantiene el tamaño de la consola, así el
  arma se dibuja en su recuadro.
- **Generación de cuadros, una mancha al lado del cazador en movimiento:** donde el cazador o un monstruo se mueve para
  un lado y el suelo para otro, cada píxel de la imagen hecha ahora toma el movimiento que le corresponde, así el suelo
  ya no se arrastra con ellos. Con las mismas imágenes, alrededor de una quinta parte menos de zonas mal hechas.
- **Adreno 650 y otras con un driver del sistema con Vulkan 1.1, rectángulos en el resplandor (bloom):** ahora cada
  pasada cubre su imagen entera. A confirmar por quienes tienen esa GPU.
- **De vuelta al driver de GPU del sistema después de uno propio** salía la pantalla de error hasta borrar a mano
  `user/cache/pipelines/driver-*.bin`: ahora las pipelines que guarda el driver quedan para el driver que las hizo, y el
  archivo de otro driver se borra solo. El primer arranque después de actualizar las vuelve a hacer una vez.
- **Pantalla de archivos del juego después de actualizar:** el aviso de una librería de código de otra versión ahora
  dice por qué (cada versión trae su propio código del juego) y te lleva a **Crear en este teléfono**.
- **Registros:** menos líneas repetidas (el "Not connected yet" de la red local unas pocas veces, las direcciones que
  faltan en una sola línea), y un minuto sin imagen con el juego ocupado dice dónde estaba el juego.

## 1.0.2.6

**Crea tu librería de código de nuevo.** A diferencia de la 1.0.2.5, esta versión necesita una nueva: ahora los
monstruos chicos se sincronizan en línea (más abajo), y eso cambia el código del juego. La primera vez que abres la
1.0.2.6, la app dice que tu librería es de otra versión: toca **Crear en este teléfono** (o créala en una PC con la
herramienta de esta versión, como en el paso 3, y copia los dos archivos a tu carpeta). En PC, `MH4U.exe` dice lo mismo:
toca **Crear el código del juego en esta PC** y después **Crear** (las herramientas ya están si la creaste en esta PC
antes). Tu partida, tus ajustes y tus perfiles de controles quedan como están.

La 1.0.2.6 trae las opciones en línea del MHGU para Android, tres filas del port del MHXX, menos gráficos armados de
nuevo, Mipmaps y menos trabajo para el renderer.

### En línea, como en el MHGU para Android (engranaje, **Multijugador**)

- **Vida de los monstruos** (una página nueva): la vida de los monstruos grandes en las misiones del Gathering Hall según
  la cantidad de cazadores en la misión, un valor para 1, 2, 3 y 4 cazadores (x1.00 es la del juego, como viene). Se
  aplica desde la próxima misión. En el Gathering Hall de otro se usan los valores de su anfitrión, así todos pelean
  contra el mismo monstruo (entre jugadores de esta app; quien juega con Azahar ve la vida del juego).
- **Misiones de la Caravana en el Gathering Hall** (activado como viene): en el mostrador del Hall, L o R con las tarjetas
  de misiones a la vista cambia a las misiones de la Caravana (de 1 a 3 estrellas en el mostrador de rango bajo, de 4 a 10
  en el de rango alto), para jugarlas juntos; L o R otra vez, las del Hall. Una que tu partida no desbloqueó se ve, pero el
  juego no te deja tomarla. Todos los que se unan necesitan esto activado. La vida de sus monstruos grandes: **Misiones de
  la Caravana en el Hall** (x2.00 como viene, en la página **Vida de los monstruos**) y después el valor de los cazadores.
- **Sincronizar monstruos chicos** (activado como viene): en una misión con otros, el primer cazador que llega a una zona
  mueve sus monstruos chicos y los demás ven los mismos en los mismos lugares. Antes cada teléfono movía los suyos, así
  que estaban en otro lugar en cada uno. Todos lo necesitan activado; apagado, cada uno mueve los suyos otra vez. Por esto
  la librería de código es nueva.

### Del port del MHXX

- **Pasto** (engranaje, **Gráficos y audio**, debajo de **Efectos**; activado como viene): apagado, no se dibujan los
  campos de pasto que cubren el suelo en algunos mapas, para un teléfono débil. Se aplica al momento.
- **Saltar escenas con A** (engranaje, **Juego**, **Comodidades**; activado como viene): mientras se ve una escena del
  juego (de la historia, o al llegar a un lugar nuevo), A muestra el resto en un momento. Todo lo que pasa en ella sigue
  pasando, en orden.
- **Comer y beber más rápido** (engranaje, **Juego**, **Comodidades**; apagado como viene): pociones, bebidas y carne tan
  rápido como con la habilidad Comer rápido, sin tenerla; **Más rápido aún** acelera todavía más las bebidas. Igual no se
  puede caminar mientras bebes. Reemplaza a los dos trucos para comer que las versiones anteriores sumaban a tus trucos:
  se sacan, y si uno estaba activado, la comodidad queda activada igual.

### Gráficos

- **Menos gráficos armados de nuevo:** el juego carga sus programas de vértices uno encima del otro, así que un programa
  que venía después de uno más largo parecía nuevo, y los gráficos que lo usan se volvían a armar mientras la imagen
  esperaba. Ahora un programa se reconoce por la parte que el juego ejecuta, y la imagen es la misma. El primer inicio
  después de actualizar vuelve a armar la lista guardada de gráficos, una vez.
- **Mipmaps** (engranaje, **Gráficos y audio**; activado como viene): las texturas lejanas se dibujan con las copias más
  pequeñas que el juego trae de ellas, con los filtros y el nivel de detalle del propio juego, como las dibuja la
  consola: el suelo, las paredes y el pasto lejanos ya no titilan al mover la cámara. Apagado: cada textura a su tamaño
  completo, como antes. Se aplica al momento.
- **Menos trabajo para el renderer:** la parte del dibujo que corre en el procesador hace el mismo trabajo en menos tiempo
  (menos comprobaciones y copias por cada cosa que dibuja), y antes de usar una imagen la tarjeta gráfica ya no espera a
  una etapa de trabajo que el renderer nunca le da. La imagen es la misma. Donde el procesador frenaba al renderer, son
  más cuadros; en un teléfono que ya llega a la frecuencia de su pantalla no cambia nada.

### Arreglado

- **Terminar la espera, en línea, ahora espera a todos:** después de una misión con otros, mantener ZL+ZR (engranaje,
  **Juego**, **Terminar la espera (mantener)**) terminaba la espera solo de quien los mantenía: ese jugador pasaba a las
  recompensas mientras los demás seguían parados en el mapa, esperando. Ahora la espera termina cuando todos los
  jugadores de esta app en la misión mantuvieron los botones, como dice la ayuda de la opción y como en el MHGU para
  Android. Solo, sigue terminando en el acto.
- **Hubs con el servidor predeterminado:** el servidor de hubs predeterminado ahora es `meoli.viewdns.net`, que mantiene
  Klark231, un jugador de la comunidad (no este proyecto), y aloja los hubs del MH4U. El de antes, que mantienen
  jugadores del MHGU, solo lista los hubs del MHGU: respondía que la app usa otra versión y la app decía que "no
  respondió", así que los hubs del MH4U nunca anduvieron ahí. Si dejaste el predeterminado, la app pasa sola al nuevo;
  un servidor que escribiste queda como está. Un servidor que no aloja los hubs de este juego ahora lo dice (en
  **Comprobar el servidor de hubs**, al crear un hub y al entrar a uno) en vez de "no respondió".
- **PC, una carpeta con letras que no son del inglés:** con `MH4U.exe` en una carpeta cuya ruta tiene letras como é, ñ,
  cirílicas o japonesas, en un disco sin nombres cortos (8.3) de archivo (casi todos los que no son C:), el juego no leía
  las opciones que guarda en `user\mh4u.ini` (las comodidades, las ayudas de caza, el multijugador y el resto) y jugaba
  con las que vienen por defecto. Ahora las lee.
## 1.1.9-g100

Se instala encima de la 1.1.6; tu librería de código sigue sirviendo.

EL BLOOM, POR EL PUERTO ORIGINAL, COMO PEDISTE. El "Bloom (ajustado)" se fue - la fila, sus
deslizadores, toda la cadena ajustada, eliminada. Lo que brilla ahora es el bloom propio del motor
del juego, corriendo otra vez por el puerto original: la fila Bloom del juego vuelve a funcionar,
al momento (1.1.6 había forzado el pase del motor apagado, y en tu teléfono la fila no cambiaba
nada - tu log muestra que la cambiaste cuatro veces sin efecto).

UNA OPCIÓN LATERAL PARA SU INTENSIDAD, tu pedido: "Brillo del bloom" (Gráficos y audio > la página
del Filtro de escalado), de 5 a 200 %, 100 exactamente como lo dibuja el juego, menos más tenue -
el resplandor ajustado al dibujarse, los valores propios del juego intactos. Se aplica al momento.

Nota, con honestidad: el pase de bloom del motor cuesta unos 15 FPS en este teléfono (trabajo
propio del motor de la 3DS; la fila Bloom que lo apaga es tuya - la de brillo sólo ajusta lo que
dibuja).

## 1.1.6-g100

Se instala encima de la 1.1.5; tu librería de código sigue sirviendo.

El bloom es TU plan esta vez, y el log que mandaste lo probó: con el bloom del motor encendido, tu teléfono
corría a 39-43 FPS; apenas lo apagaste, 54-57. El bloom del motor cuesta unos 15 FPS en tu MT6789 - así
que nunca más corre (el port se salta su pase para siempre). La fila Bloom (filtros de pantalla, en
Jugabilidad) ahora significa NUESTRO bloom ajustado: encendido (como viene la app), la cadena a un cuarto
de resolución con la máscara VERTICAL, tus propios números - la banda del cielo a un octavo de la fuerza
("un cuarto de la mitad del nativo"), la del suelo nada, el medio (armas, monstruos, fuegos) completo;
fuerza 90, umbral 62 de fábrica, ambas filas al lado. El brillo de un arma se ve claro; el cielo susurra;
el suelo queda oscuro. Apagado: ningún bloom.

El look de los números es el de Wilds, vivo: cada uno aterriza con un resorte (easeOutBack: salta past su
tamaño y se asienta, un vaivén al caer) en vez de un simple fundido, en píxeles enteros (nítido - un toque
más chico, 0.85 del tamaño). El daño fijo va entre corchetes [25], una parte dura lleva su anillo tachado
(el signo nulo), un crítico negativo su línea de menos y uno positivo su estrella.

No terminado esta rueda (próxima entrega): la exactitud (separar los golpes múltiples del mismo cuadro en
números por golpe) y el suavizado de movimiento en la generación de cuadros - ambos anotados en el
PHASE-8-LOG como pasos siguientes; la matemática del daño sigue como en la 1.1.5.

## 1.1.5-g100

Se instala encima de la 1.1.4; tu librería de código sigue sirviendo.

Los veredictos de esta ronda apuntaban al modelo mismo, y la investigación dijo lo mismo: es el rework, con los
números de daño del propio juego (la fórmula de daño de MH4U, las zonas de golpe de sus 104 monstruos) como
referencia.

- **Las partes por fin conservan su identidad, y los colores las siguen.** La 1.1.4 decía "la misma parte" por
  el lugar en el mundo del golpe - pero el monstruo se mueve, así que la cabeza de un Gran Jaggi que caminaba
  nunca era la misma cabeza dos veces, la parte nunca llegaba a sus tres golpes, y todos los números salían
  blancos (sólo el Fuego de Wyvern se notaba: él solo es daño fijo). La parte se dice ahora por su DESPLAZAMIENTO
  desde el centro del monstruo, que viaja con el cuerpo: la cabeza sigue siendo la cabeza mientras camina, gira y
  cojea. Los cortes están en 1.15 / 0.85 (la propia relación cabeza/cuerpo del dataset de 104 monstruos es 1.57
  a la mediana; la cabeza del Gran Jaggi es 75 de corte contra 48 del cuerpo): una seguidilla en la cabeza sobre
  una racha de cuerpo muestra amarillo en cada golpe, una de patas con caparazón blanco-grisáceo, blanco entre
  medias - como los muestra Wilds (blanco una parte dura, amarillo una blanda, rojo daño fijo).
- **Los cartuchos y el Fuego de Wyvern leen como el daño fijo que son.** El juego no toma zona de golpe de ellos
  ("no importa dónde pega un cartucho", el FAQ de lanza pistola de GameFAQs), así que ninguna palabra de parte
  significa algo en ellos: una racha de golpes que queda plana (cada golpe dentro del 8 % del anterior) y por
  debajo de la racha del monstruo es un cañonazo - rojo, el color del daño fijo, desde el cuarto cartucho. El
  veneno, las bombas y los barriles conservan su rojo como siempre.
- **El tamaño es el del daño mismo, absoluto - todo monstruo y toda arma en la misma escala.** La 1.1.2-1.1.4
  escalaban cada golpe contra la racha de su propio monstruo, y en un Gran Jaggi de 2600 de vida cada estocada
  de rango bajo leía "1.0 de la racha" - todos los números del mismo tamaño, tu "los cálculos no cuadran".
  Ahora 25 de daño lee 0.95 de la altura base, 100 lee 1.35, 250 lee 1.65, 400 y más el 1.9 completo - una
  cacería de rango bajo y una de 140 de rango alto en la misma escala, como en Wilds.
- **El look de los números es el de Wilds, no texto plano.** Cada número entra con un destello donde cayó (un
  anillo suave de su propio color en su primer cuarto de segundo), salta desde el 45 % de su tamaño, lleva un
  contorno más grueso (12 % de su altura), sube un quinto de la pantalla y se desvanece en 1.2 s; la estrella
  del crítico sigue barriendo sobre su número.
- **El bloom propio de la app (el brillo) se quitó, por tu palabra.** El brillo que valía la pena era el del
  juego - el bloom del motor 3DS, en la lista de filtros de pantalla (Jugabilidad), que ilumina el brillo de las
  armas y el cielo en la imagen que la app ya recibe; el halo de post-proceso de la app agregaba poco o nada
  encima y costaba su cadena a un cuarto de resolución. Las filas se fueron, y un Bloom=on de un ini viejo ya
  no corre la cadena. El bloom de tu mh4u.ini (el del juego, la fila "Bloom" de los filtros de pantalla) es el
  que queda - estaba apagado en tu ini; encender esa fila es lo que enciende las armas.

## 1.1.4-g100

Se instala encima de la 1.1.3; tu librería de código sigue sirviendo.

Tres veredictos del tercer registro, cada uno con su causa encontrada en él, y el cuarto (la caída de fps) dejado
de lado como pediste. Los números de daño tuvieron el arreglo de verdad esta vez - el que necesitaba cambiar el
modelo, no los números.

- **Los colores de los números de daño son ahora los de la parte, no los del golpe.** El modelo viejo comparaba
  cada golpe con el promedio del monstruo y sólo podía cambiar de color en un golpe de suerte: blanco o amarillo,
  el gris casi nunca - lo que viste, exactamente. Ahora una seguidilla sobre una parte le arma su propia línea
  base, y la línea base de la parte contra la racha del monstruo es la blandura de la parte: una parte que golpeas
  siempre y que siempre da alto muestra amarillo en TODOS sus golpes (el dorado de los puntos débiles de Wilds),
  una que da bajo, blanco-grisáceo en todos (el gris de las partes duras), blanco entre medias - y lo que no tiene
  lugar de golpe (bombas, veneno, los barriles) es rojo, daño fijo, del tamaño que sea (antes la bomba de 100 no
  era "suficientemente chica", y salía blanca). Una parte necesita tres golpes para decir su color; los primeros
  son blancos, con honestidad. La estrella del crítico va encima como siempre (un golpe 1.2x / 0.8x la línea base
  de la parte).
- **Las animaciones del estilo Wilds se ven de verdad ahora.** El número dura 1.2 s (eran 1.0), entra con un
  salto de 0.16 s completos desde el 45 % de su tamaño (eran 0.10 s desde el 65 % - se acababa en seis cuadros, se
  leía como "planos, sin animaciones"), y sube un quinto de la pantalla (era un décimo). El número del crítico
  sigue entrando más grande, con la estrella barriendo sobre él.
- **El pase brillante del bloom tiene una rodilla suave.** Tu umbral de 95 era un corte duro en 242/255 aplicado
  después del promedio de 4 taps del propio pase - sólo un cielo a 250+ podía pasarlo, así que no brillaba nada:
  matemáticamente vacío. Ahora la franja debajo del umbral entra desvaneciéndose (una rodilla del 15 % + un cuarto
  del rango del umbral): al 95 tuyo las cosas más brillantes brillan (250 y 235 plenos, 220 al 70 %), y al 60 las
  fuertes - la fila del umbral sigue significando algo, y la ayuda dice qué bajar primero si no brilla nada. La
  ayuda también responde tu pregunta: el "Bloom (brillo)" de la app y el "Bloom" del juego (los filtros de
  pantalla de Jugabilidad, apagado en tu ini) son dos cosas distintas - el brillo que querés es la fila de la app.
- **Las "sombras en línea" junto a los muros son los afiladores, suavizados.** SGSR 1 corre en tu teléfono por
  primera vez (el arreglo de la 1.1.3) al EdgeSharpness 2.0 completo de Qualcomm, y tu fila de nitidez de FSR
  estaba en 100 - los dos son sobre-afilado, y su halo es exactamente una línea clara y una oscura junto a cada
  borde de contraste. El de SGSR es 1.6 ahora (bordes nítidos, sin halo), y la fila de nitidez de FSR 1 llega a 95
  con la ayuda diciendo por qué - tu 100 baja a eso.

## 1.1.3-g100

Se instala encima de la 1.1.1 y la 1.1.2; tu librería de código sigue sirviendo.

El registro del jugador era de la 1.1.1, y condenó tres defectos más - el filtro SGSR que nunca corrió en su
teléfono, el bloom que probó en ese camino, y el bug del voto de la generación de cuadros de la propia 1.1.2.
Los tres arreglados, y la última pieza que faltaba a los números de daño (el crítico) con ellos.

- **SGSR 1 ya funciona en Mali.** Su shader usaba `highp` dentro de expresiones (el calificador de un
  constructor - la laxitud de Adreno, ilegal en ESSL estricto), y todo driver Mali, el del jugador incluido,
  rechazaba el shader entero: "Expected literal or '(', got 'highp'", y la pantalla caía a bilinear sin decirlo.
  Los calificadores se fueron de los tres constructores; SGSR 1 compila y corre donde nunca pudo.
- **El bloom funciona y cuesta menos también en el camino de SGSR.** El jugador encendió el bloom con `Upscale =
  sgsr1` - el único camino que la 1.1.2 no arregló: seguía corriendo los dos pases de combinación y copia a
  resolución completa, y con el propio SGSR no disponible (el fallo de arriba) el brillo era lo único que esos
  pases hacían. El pase de SGSR agrega el bloom ahora (como el de FSR 1 desde la 1.1.2): la cadena corre hasta su
  resultado de media resolución, la combinación y la copia desaparecen de los dos caminos. Y el tap del bloom de
  FSR 1 tenía un bug real - su lugar en la imagen de media resolución estaba mal calculado (el doble de lejos,
  hacia la esquina: el brillo caía del lado equivocado); el mapeo está arreglado.
- **El voto de la generación de cuadros vuelve.** El código de la 1.1.2 tenía un desliz de unidades (un conteo en
  segundos contra 1e9 - nunca cierto), así que una vez hechas las imágenes la pantalla nunca volvió a pedir el
  límite de FPS: el panel se quedaba al doble del límite sin hacerse imagen alguna. Arreglado, y un voto ahora
  dura 10 s (un teléfono al borde de poder hacer las imágenes ya no voltea el modo de la superficie cada pocos
  minutos).
- **La estrella del crítico por fin aparece.** El código que la dibuja estaba desde la 1.1 y nunca se disparó: el
  crítico (el 1.25x/0.75x de la afinidad) no se distingue del daño de un solo golpe. Un combo sobre una parte le
  da ahora su propia línea base (el mismo lugar golpeado otra vez: una racha firme de golpes); un golpe 1.2x esa
  línea base es crítico positivo (la estrella rosa sobre el número, el número más grande), bajo 0.8x negativo (la
  estrella azul debajo). Los tres primeros golpes de una parte asientan la línea base; un lugar golpeado una vez
  no dice nada - sin crítico, con honestidad. Solo el estilo Wilds, como antes.

## 1.1.2-g100

Se instala encima de la 1.1.1; tu librería de código sigue sirviendo: no hace falta crearla de nuevo.

1.1.2-g100 responde a la segunda ronda de pruebas del jugador (el teléfono G99, Infinix X6882): los fps que caían más
que antes y los puntos de 20, los números de daño que nunca cambiaban de color ni tamaño, y el bloom que costaba
demasiado.

- **El período de la pantalla, leído con honestidad.** El Choreographer fallaba (un callback tarde o temprano) y el
  período medido saltaba a un disparate (16,8 ms en una pantalla de 120 Hz en el registro): cada cadencia, margen y
  puerta de la generación de cuadros construidos sobre él estaban mal - la cadencia oscilando entre 2, 3 y 4 vsync, el
  margen subiendo a 25 ms contra una cadencia de 16,7 ms, el juego a 30-40 donde se pedían 60. Un período nuevo se toma
  solo tras repetirse dos segundos; una falla se descarta entera.
- **El voto de la tasa sigue al veredicto.** Con la generación de cuadros encendida, a la pantalla se le pedían el
  doble del límite de FPS desde el arranque (120 Hz) pudiera o no el teléfono hacer las imágenes; uno que no puede,
  corría el juego a la mitad de lo que podía con el costo de las imágenes encima. El voto es el doble solo mientras de
  verdad se hacen imágenes, y el límite mismo cuando la generación se rinde o lleva parada.
- **El margen nunca sobre la cadencia.** La consulta de marcas de tiempo nunca funcionó en el driver de este teléfono
  (268 EGL_BAD_ACCESS en el registro): tras 8 fallos se abandona, el margen queda en el plazo de la pantalla + 2 ms. Y
  un margen subido ya no puede pasar la cadencia misma (25,1 ms sobre una cadencia de 2 vsync de 16,7 ms era cada
  cuadro tarde, las ranuras deslizándose un período cada vez - los puntos de 20 fps).
- **Los números de daño dicen qué recibió el golpe.** El tipo del número era una constante (las ramas de color eran
  código muerto desde el primer día - los números no podían cambiar de color): cada golpe se pesa ahora contra la
  racha de golpes de su propio monstruo - muy por encima una parte blanda (amarillo), muy por debajo una dura
  (blanco-gris), entre medias blanco, y el daño fijo (veneno, bombas) rojo. El tamaño se mueve con la misma razón, sin
  escalones: un golpe el doble de la racha, el doble del tamaño; uno liviano, siete décimas. Solo el estilo Wilds; los
  demás como estaban.
- **El bloom cuesta menos de la mitad.** Los pases de combinación y copia (ambos del tamaño completo de la imagen,
  encima de la cadena de resolución de cuarto) desaparecen del camino de FSR 1: el brillo se agrega dentro del propio
  pase de escalado. Y una fuerza de 0 (lo que escribió la primera ejecución) no mostraba nada: encender el bloom
  lleva una fuerza de 0 a su 35 % de fábrica, una vez.
## 1.0.2.5

Se instala encima de la 1.0.2, y tu librería de código sigue sirviendo: no hace falta crearla de nuevo.

La 1.0.2.5 es una actualización chica: menos trabajo para el teléfono en cada cuadro, y dos arreglos para los teléfonos
20:9 y 19,5:9.

- **Menos trabajo para el teléfono en cada cuadro:** los modelos 3D del juego se volvían a copiar para la placa de video
  en cada cuadro, aunque casi todos no cambian de un cuadro al siguiente. Ahora cada uno se copia una vez y se vuelve a
  usar hasta que el juego lo cambia, y la imagen es exactamente la misma: en el pueblo se ahorran unos 1,3 MB de copias
  por cuadro, en una misión unos 0,4 MB.
- **Las barras de vida de los monstruos ya no quedan debajo del contador de FPS:** en los teléfonos 20:9 el contador de
  arriba tapaba las barras. Donde se juntan, las barras ahora van justo debajo de él; en pantallas más angostas no
  cambia nada.
- **Acomodar el HUD para el táctil** (nuevo, activado por defecto: engranaje, **Controles**, **Controles táctiles**):
  mientras los controles táctiles están en la pantalla de un teléfono 20:9 o 19,5:9, el mapa que el juego dibuja en la
  pantalla principal (en una expedición, o cuando el Mapa no está entre tus paneles de la pantalla táctil) va a la
  izquierda de los botones de arriba a la derecha en vez de quedar debajo. Se sigue pudiendo mover en **Personalizar
  controles y HUD**. Desactivado, o con un mando, el mapa queda donde lo pone el juego.

## 1.0.2

Tu librería de código sigue sirviendo: no hace falta crearla de nuevo.

La 1.0.2 trae MH4U para PC, arreglos de lo que reportaron desde la 1.0.1.1 y una buena tanda de sus sugerencias, casi
todas en los dos ports.

**MH4U para PC.** La misma carpeta del juego ahora se juega en una PC con Windows: `MH4U-PC-1.0.2.zip` en la versión
publicada, con su SHA-256. La librería de código de la app de Android sigue sirviendo: no hace falta volver a armarla
para el teléfono.

### MH4U para PC (nuevo)

- `MH4U.exe` corre tu propia copia de forma nativa en Windows 10 y 11 (64 bits, una tarjeta gráfica con Vulkan), con el
  mismo runtime, los mismos ajustes, partidas, mods y multijugador que la app. El zip trae solo el programa, nada del juego.
- **El código del juego lo crea el mismo programa** con tu propio juego y su actualización, en tu PC: la primera vez
  descarga Python y Zig (unos 90 MB, verificados con su SHA-256), y después tarda de 10 a 40 minutos, con prioridad baja.
  **Cancelar**, **Seguir** y **Empezar de cero** como en el teléfono; los mods de código de la carpeta `mods` entran, como
  en la app. Más adelante: **F1**, **Sistema**, **Código del juego**, **Crear el código del juego**.
- **Teclado y ratón:** WASD, el ratón gira la cámara, el clic izquierdo ataca, F es A, un toque de Alt fija la cámara, el
  clic derecho es A solo con el arma afuera; cada tecla se puede cambiar (hasta tres por botón, también botones del
  ratón); **F2** lista tus controles sobre el juego; **1** a **4** los atajos de objetos de la pantalla táctil; **/** el chat.
  WASD mueve el cursor en los menús del juego; el nombre del cazador y el chat se escriben con el teclado.
- **La pantalla táctil** al lado de la de arriba (lo de fábrica en PC), debajo, en una esquina o en su propia ventana, con
  el ratón como tu dedo; el modo de pantalla única como en la app.
- **Ventana:** pantalla completa sin bordes de fábrica, cualquier ventana o pantalla completa exclusiva (**F11** /
  **Alt+Enter**); la imagen sigue la forma de la ventana en vivo, de 5:3 a ultra ancha; **Anclaje del HUD** para
  pantallas anchas.
- **Cuadros por segundo:** límites de hasta 240 o **Sin límite**, VSync encendido o apagado; sin límite en la PC del
  desarrollador (3440x1440, 6x), de 293 a 315 en la aldea, de 408 a 420 en el salón y de 305 a 310 en una misión; los
  límites se mantienen firmes. **Iniciando el juego...** se ve hasta la primera imagen. **Mostrar FPS y datos de la PC**
  (Básico, Completo). **Filtro de escalado** (Suave,
  Píxeles nítidos, Vecino más cercano o FSR 1), **Salida HDR** (apagada de fábrica), **GPU**.
- **Mandos:** START y SELECT abren los ajustes, el clic del stick derecho fija la cámara, **Íconos de los botones** al
  estilo de tu mando; **Apuntar con giroscopio** lee el giroscopio de un mando.
- **Partidas:** tu partida en `%APPDATA%\MH4U`; **Importar partida**, **Exportar partida** y **Carpeta de partidas** como
  en la app, con copias en `save_backups`. **Importar DLC y misiones de evento** y **DLC en todas las partidas** como en
  la app.
- **Discord Rich Presence**, y **Verificar archivos del juego**. Si el juego se cierra por un error, una ventana dice qué
  pasó y abre la carpeta del registro.
- **Pausar en segundo plano** detiene el juego mientras su ventana está minimizada; **Buscar actualizaciones** busca una
  versión nueva en GitHub como mucho una vez al día y avisa al arrancar la próxima vez; **Imágenes de los botones**
  agrega tus propias imágenes para los controles táctiles en una PC con pantalla táctil.
- **El menú F1 es el de la app:** las mismas páginas, secciones y nombres, con las filas propias de la PC (ventana,
  VSync, teclado y ratón, HDR, GPU, Discord) en los lugares donde las tiene el MHGU para PC.

### Arreglos

- **El engranaje se movía al abrirse un menú** y quedaba encima de otros botones: en el modo de pantalla única se iba a
  la esquina de la pantalla (y con la esquina de la pantalla táctil sobre su lado, se corría con los botones de ese
  lado). Ahora debería quedar donde está, o donde lo pusiste en **Personalizar controles y HUD**.
- **Objetos rápidos: la pieza se volvía una copia chica de la pantalla de arriba** a los pocos segundos, hasta que la
  tocabas, y la esquina de la pantalla táctil mostraba un destello de la pantalla de arriba al abrirse. Las dos cosas se
  fueron.
- **La cruceta de menú no aparecía en la ventana de Entregas**
  ([#73](https://github.com/khorne-hub/4u-native/issues/73)): en **Entregar**, con la cantidad, quedaban los controles
  de caza. Ahora aparece ahí, como en la caja de suministros.
- **El Mapa de la zona movido en Personalizar controles y HUD dejaba atrás el mapa completo**
  ([#72](https://github.com/khorne-hub/4u-native/issues/72), [#75](https://github.com/khorne-hub/4u-native/issues/75),
  [#76](https://github.com/khorne-hub/4u-native/issues/76)): cuando la pantalla principal muestra el mapa completo del
  coto, ahora va con la pieza, así la flecha del cazador ya no queda fuera del mapa.
- **Teléfonos cuyo driver necesita mucha memoria para shaders muy grandes** (un Exynos 2200 se cerraba a los pocos
  segundos de abrir): los shaders de respaldo grandes ya no se arman de antemano, nunca dos a la vez, ni justo después
  de una sesión que se cortó armando uno. Debería dejar de cerrarse (no probado en ese teléfono).
- **Una lista de shaders guardada que crecía durante semanas** (en una Adreno 610 rompía texturas y sacaba el aviso del
  "camino más lento"): la lista guarda los 16.384 shaders más usados, y el arranque deja de armarlos de antemano cerca
  del límite de mapas de memoria del teléfono. Debería desaparecer.
- **La creación en el teléfono se pausaba "por calor" con el teléfono frío** (batería a 35 °C): algunos teléfonos dicen
  estar calientes sin estarlo; con la batería por debajo de 40 °C esa lectura ya no debería pausar la creación.
- **Las primeras cargas después de mucho tiempo en segundo plano** podían tardar mucho más que lo normal: al volver
  después de un minuto o más, la app le pide enseguida a Android la memoria del juego, así que deberían tardar lo de
  siempre.
- **Perfiles de controles: el perfil 1 volvía al diseño de fábrica** al pasar a otro perfil sin guardar. Dejar un perfil
  ya no debería vaciarlo, y el editor debería preguntar antes de que **Cargar** o **Nuevo** descarten cambios sin
  guardar.
- **Glaive insecto: para lanzar el kinsecto hacía falta deslizar de R a X y volver:** un solo deslizamiento de R a X
  debería lanzarlo ahora.
- **El giroscopio con los controles de arco Tipo 2** se cortaba en el modo de apuntar: debería seguir girando la mira
  mientras el arco se tensa y carga.
- **Diseño de emulador:** las filas de **Botones en la pantalla** ahora también deberían mostrar u ocultar sus propios
  botones.
- **Los controles táctiles desaparecían en plena partida:** si algo que el teléfono toma por un mando los oculta, tocar
  el juego unas veces debería decir qué dispositivo es y cómo verlos igual.
- **Las imágenes del juego y las de un pack de texturas aparecían en la galería del teléfono:** un `.nomedia` en la
  carpeta del juego las deja afuera.
- **Rendimiento:** la conversión de imágenes que el juego pide cada pocos segundos es varias veces más rápida, y el
  renderer ya no guarda un registro que nadie leía justo después de cada carga. En teléfonos modestos los primeros
  segundos después de una carga deberían ir más parejos.
- **Un teléfono que entraba al hub de una PC salía del Salón a los pocos minutos** (con la PC de anfitrión): la conexión
  del juego lleva todo en orden, así que un paquete perdido camino a un servidor de hubs lejano frenaba el resto cerca
  de un segundo, y el juego lo tomaba como un jugador que se había ido. En un enlace lento (150 ms o más de ida y
  vuelta) cada paquete ahora va dos veces, a 40 ms, así que una pérdida sola ya no frena el juego, y la conexión ya no
  se angosta en esos enlaces (a veces esperaba una ida y vuelta entera para mandar). En nuestras pruebas, con un
  servidor de hubs tan lento y con tantas pérdidas como uno lejano, el teléfono se quedó en el Salón de la PC; entre dos
  teléfonos también debería ayudar. Ese enlace usa más o menos el doble de datos (unos 10 a 20 KB/s por sentido). Para
  el arreglo completo todos en el hub necesitan la 1.0.2; las versiones anteriores siguen jugando contigo como antes.
- **Los teléfonos esperan a un anfitrión que se atrasa, como la PC:** en un Salón, cuando el anfitrión no mandó nada por
  medio segundo (un hub lento, o una PC anfitriona que se traba un momento), el juego lo espera en vez de darlo por ido
  y salir del Salón.

### Lo nuevo, por sus sugerencias

- **Tamaño del HUD** (engranaje, **Gráficos y audio**, **Pantalla y HUD**): todo el HUD más chico, de 60 a 100 %, que
  cambia al mover el valor, con las ventanas de diálogo y de sí o no de las misiones.
- **Cada parte del HUD se puede achicar o agrandar** (- / + o pellizcando) **y ocultar** en **Personalizar controles y
  HUD**.
- **Botón del mapa:** un botón en el borde izquierdo muestra u oculta el mapa durante la cacería (**Controles**,
  **Botones en la pantalla**, **Botón del mapa**). La ayuda también dice cómo ver el mapa en la pantalla principal:
  quita el Mapa de tus paneles en Personalizar paneles (menú de misión).
- **Árbol de armas en la herrería:** cuando la herrería muestra un arma (Forjar o Mejorar), un botón redondo nuevo (o el
  clic de la palanca derecha) abre el árbol de esa arma, que debería verse como los árboles de la serie: cada arma es el
  ícono de su clase, leído de tu propia copia del juego y con el color de su rareza, con su nombre; las que tienes (en
  la caja o equipada), las anteriores y el paso siguiente de cada una como "?". Al lado, del arma elegida: ataque,
  elemento o estado, afinidad, defensa, ranuras, rareza y filo, y lo que hace falta para forjarla o mejorarla
  (materiales y zenny). Solo consulta: se forja en la herrería. Los nombres, en el idioma del juego. Debería salir en
  todas las pantallas de la herrería con un arma: avísennos si falta en alguna. **Controles**, **Botones en la
  pantalla**, **Botón del árbol de armas** saca el botón.
- **Caja de suministros sin espera:** en una misión cada objeto pasa a la bolsa al instante y se puede sacar el
  siguiente enseguida (antes era medio segundo cada uno). Las reglas del juego no cambian (el lugar en la bolsa, el
  máximo por objeto), y en línea el anfitrión sigue repartiendo cada objeto, así que con otros debería funcionar igual.
  Gracias a Alfonso Matador por la idea.
- **Botones combinados en cualquier botón del mando:** A, B, X, Y (por su lugar), L, R, ZL y ZR (pasada la mitad),
  START, SELECT, la cruceta, los clics de las palancas, Guide, las paletas y el panel táctil. **Apretar un botón del
  mando** toma también uno que el mapa del mando no nombra, como algunas paletas en Android. Ese botón debería apretar
  entonces el combinado en vez del suyo.
- **Hasta 15 botones combinados, cada perfil de controles con los suyos:** los que ya tenías deberían quedar en tus
  perfiles.
- **Exportar e importar un perfil de controles** en un .zip (**Controles**, **Perfiles de controles**, un perfil):
  debería llevar sus imágenes y sus botones combinados, y si ya hay una imagen con ese nombre, la nueva debería entrar
  con otro nombre.
- **Cámara solo en la mitad derecha** (**Controles**, **Controles táctiles**, apagado de fábrica): arrastrar debería
  girar la cámara solo en la mitad derecha de la pantalla.
- **Editor táctil:** un toque en el centro de la palanca o en el SELECT de la cruceta de menú debería elegirlo para una
  imagen propia.
- **Presets de color** (**Gráficos y audio**, **Color**, **Preset 1** a **3**): guardan un ajuste de color y se vuelve a
  él con **Usar**; también guardan los valores negativos.
- **FSR 1** en el **Filtro de escalado** (**Gráficos y audio**, apagado de fábrica): la pantalla de arriba agrandada con
  bordes más nítidos cuando se muestra más grande que su imagen, con su propia **Nitidez de FSR 1**.
- **Driver de GPU propio en cualquier GPU** (**Gráficos y audio**, **Avanzado**, **Driver de GPU**), bajo tu
  responsabilidad: si un driver no arranca, la app debería volver sola al del sistema. El registro y la pantalla de
  error dicen qué driver se usa.
- **Packs de texturas HD:** su presupuesto de memoria ahora sigue a la memoria libre del teléfono (con un margen y un
  techo de 3 GB), y baja cuando Android pide memoria. Los packs pueden traer texturas **.ktx2** (ETC1S o UASTC de Basis
  Universal, o RGBA8 / BC7) junto a sus .png o en su lugar; en el teléfono, por ahora, ocupan la misma memoria que un
  PNG.
- **Los números de daño** también deberían salir en los monstruos chicos, y hay un nuevo **Estilo de los números de
  daño** (**Gráficos y audio**, **Pantalla y HUD**): **Clásico**, **Con contorno**, **Compacto** y **Ráfaga** (una
  seguidilla de golpes debería sumarse en un solo número). El color **Por golpe** del MHGU (punto débil, partes duras,
  críticos, el elemento) necesita en el MH4U un cambio que obligaría a todos a volver a crear la librería de código, así
  que queda para una versión más adelante.
- **Contorno del texto** (**Gráficos y audio**, **Pantalla y HUD**, apagado de fábrica): debería dibujar un contorno
  oscuro fino alrededor de las letras del juego, para el texto que cuesta leer.
- **Sonido en las grabaciones de pantalla** (**Gráficos y audio**, **Imagen y sonido**, apagado): para los teléfonos
  cuya grabación de pantalla no graba el sonido del juego. Debería grabarlo desde el próximo inicio.
- **Multijugador › Esperar al jugador que se traba** (apagado de fábrica): cuando el juego de otro jugador se traba un
  momento (un teléfono lento, la app en segundo plano), el tuyo lo espera en vez de adelantarse, así debería ser menos
  probable que el juego lo eche. Solo entre jugadores de esta app que lo activen; toda la sala puede detenerse un
  momento. Las versiones anteriores y los emuladores juegan contigo como antes.
- **El chat en una ventana propia:** la página del chat (engranaje, **Multijugador**, **Chat**, o el botón del chat) se
  abre como una ventana más chica sobre el juego, que deja ver lo de atrás, solo con el chat: su encabezado tiene una
  pestaña por cada chat que hay ahora, el engranaje abre las opciones del chat y la X la cierra; debajo, el texto para
  escribir y **Enviar**, y las líneas, la más nueva primero, cada una sobre una tira oscura para que se lea sobre pasto
  o nieve. Los interruptores, **Amigos** y las demás opciones están en la página de opciones del chat. Arrastra su parte
  de arriba para moverla y su esquina de abajo a la derecha para cambiar su tamaño; queda donde la dejes. Mientras el
  teclado del teléfono está abierto, la ventana debería subir arriba de todo de la pantalla y usar el alto que deja el
  teclado, así el texto, **Enviar** y las últimas líneas quedan a la vista.
- **La ventana del chat flota sobre el juego:** jugando con el dedo, y en PC con el ratón, el juego sigue debajo y los
  controles táctiles funcionan alrededor. Solo los controles de la ventana toman el dedo o el clic (su encabezado y
  pestañas, el texto y **Enviar**, el tirador de la esquina); tocar su parte vacía mueve la palanca o la cámara.
  Mientras escribes, tocar o hacer clic fuera de ella la cierra, y con ella el teclado del teléfono. Un menú del juego
  que se abre la esconde hasta que ese menú se cierra, el botón de ajustes (**F1** en PC) va al menú y el botón del chat
  la cierra. En un teléfono con un mando en la mano sigue siendo un menú que se maneja con sus botones, como antes.
- **Pestañas en la ventana del chat:** Sala, General, Global y Amigos, solo las que hay ahora, cada una con las líneas
  que no leíste (hasta 99); en **Amigos**, las flechas pasan de un amigo a otro.
- **Qué tan transparente es la ventana del chat:** en las opciones del chat, **Fondo de la ventana**, **Fondo de los
  mensajes** y **Fondo del campo de escribir**, de 0 a 100 % de a 5, con - y + o una barra; el texto queda siempre
  sólido.
- **Las líneas junto al botón del chat:** 8 segundos, hasta cuatro, cada chat con su color (la sala celeste, General
  verde, Global dorado, un amigo rosa) y el nombre de cada jugador con un color propio, también en la ventana del chat;
  las tuyas no, y se van al abrirse un menú.
- **Créditos:** Créditos y licencias y el README nombran a quienes aportaron al desarrollo del port.
- **El botón del chat en Personalizar controles y HUD:** se mueve y se cambia de tamaño como cualquier botón, y queda
  guardado con el perfil de controles (opciones del chat: **Mover el botón del chat**).
- **El botón del chat en Personalizar controles y HUD:** se mueve y se cambia de tamaño como cualquier botón, y queda
  guardado con el perfil de controles (opciones del chat: **Mover el botón del chat**).
- **El pad de menú, prendido o apagado:** el pad que aparece en los menús del juego se apaga en engranaje,
  **Controles**, **Botones en la pantalla**, **Pad de menú** (prendido de fábrica); su ayuda ahora dice qué mueve el
  cursor sin él.
- **Aparatos con dos pantallas** (AYN Thor, Retroid Pocket Duo): **Gráficos y audio**, **Pantalla y HUD**,
  **Disposición**, **En la segunda pantalla** pone la pantalla táctil en la segunda pantalla, y se toca ahí; si esa
  pantalla se va, vuelve la disposición que tenías. Apagado de fábrica, y solo aparece si hay una segunda pantalla.
  Todavía no se probó en uno de esos aparatos: debería funcionar, cuéntennos cómo anda.
- **En lado a lado**, la pantalla táctil debería quedar fuera del agujero de la cámara o la muesca del borde.
- **Ajustes:** un valor demasiado largo para su fila ahora debería deslizarse despacio en la fila elegida o tocada, para
  poder leerlo entero.
- **Escalado rápido (más FPS)** (engranaje, **Gráficos y audio**, apagado de fábrica): agranda la imagen del juego de
  forma más simple cuando la resolución 3D no es el tamaño con que la muestra tu pantalla (por ejemplo 2x en una
  pantalla de 720 líneas): los teléfonos débiles ganan muchos cuadros por segundo (un Moto g06 en modo Normal a 2x:
  pueblo 47 → 56 FPS, Salón 45 → 57, campo 40 → 50). Algunos colores pueden variar apenas.
- **El menú de ajustes, ordenado como el del MHGU:** las mismas páginas, secciones, orden y nombres en las dos apps. En
  **Pantalla y HUD**: **Campo de visión**, **HUD en los bordes**, **Tamaño del HUD**, **Contador de FPS**, **Contorno
  del texto** y después la sección **Ayudas de caza**. **Filtro PS1** va antes de **Sombras**; en **Controles
  táctiles**, **Pulsación larga oculta los controles** va después de **Palanca flotante**; en **Avanzado**, **Generación
  de cuadros** va después de **Borrar la caché de shaders** y la sección **Driver de GPU** queda al final; **Licencias**
  está debajo de **Mostrar los créditos**. Dos filas tienen los nombres del MHGU: **Agregar un mod** (el .zip) y
  **Agregar trucos**. Tus ajustes quedan como están.

## 1.0.1.1

Tu librería de código sigue sirviendo: no hace falta crearla de nuevo.

La 1.0.1.1 es una actualización chica después de la 1.0.1: arreglos de lo que reportaron, el filtro PS1 que pidieron y
los objetos rápidos en la pantalla principal.

### Arreglos

- **"Recolectar todo de un toque" cerraba el juego** ([#71](https://github.com/khorne-hub/4u-native/issues/71)) en los
  puntos de varios usos y al tallar, con la versión europea del juego cuyo código se armó con la 1.0: a ese código le
  faltaban los lugares del juego que agregó la 1.0.1, y la opción llamaba a uno equivocado. Ahora la app los completa
  sola, sin rearmar nada, y si alguna vez faltara uno la opción no haría nada en vez de cerrar el juego.
- **El nombre del monstruo en las barras de vida** no se veía en los teléfonos: ahora se lee de los archivos del juego
  como los lee el juego.
- **Arco: al soltar el disparo la flecha va sola al monstruo**, como se pidió para la 1.0, que solo andaba con Fijar
  objetivo y con uno de los dos controles de arco del juego. Ahora va al monstruo que fijaste o elegiste con la cámara
  de objetivo, o si no al monstruo grande más cercano que se ve, con o sin Fijar objetivo y con cualquiera de los dos
  controles de arco. Si al tensar giras la cámara, o arrastras sobre Disparo, lejos del monstruo, la flecha va adonde
  apuntas. Engranaje, **Controles**, **El arco apunta al monstruo** (activado). Si en el juego el arco se tensa con R,
  el botón táctil Disparo ahora tensa y dispara (antes abría el modo de apuntar).
- **La creación en el teléfono parecía trabada en 10 %** ("Traducir el código del juego"): partes de la traducción
  trabajaban minutos sin mostrar avance. Ahora el porcentaje avanza todo el tiempo, el reloj de la pantalla sigue
  corriendo, usa un poco menos de memoria y, si se queda callada, su registro dice cada minuto qué está haciendo. Si
  la tuya se quedó ahí, actualiza y toca **Seguir**: continúa desde donde quedó.
### Lo nuevo, por sus sugerencias

- **Filtro PS1**, apagado por defecto (engranaje, **Gráficos y audio**, **Filtro PS1**): el aspecto de los juegos 3D
  de fines de los 90. Texturas en bloques grandes y nítidos, la imagen de la pantalla de arriba en las 240 líneas de
  la consola con colores más fuertes y colores de 15 bits con un patrón fino de puntitos, polígonos que tiemblan y
  texturas que se doblan, y líneas de barrido suaves que parpadean. No cambia ningún otro ajuste, y la pantalla
  táctil, los controles táctiles y nuestros menús siguen nítidos. Gracias a Ysacaiah por la idea.
- **Modo gama baja › Ladrillo**, un nivel nuevo por debajo de Tostadora, para los teléfonos más débiles: todo lo de
  Tostadora, y las texturas del mundo 3D a un dieciseisavo de su tamaño, en bloques grandes y nítidos, así el teléfono
  lee menos memoria en cada cuadro. Ladrillo es para los FPS, el filtro PS1 es para el aspecto, y se pueden usar
  juntos.
- **Mostrar objetos rápidos**, apagado por defecto (engranaje, **Gráficos y audio**, **Pantalla y HUD**): en una
  misión, el panel de objetos rápidos de la pantalla táctil también se ve en la pantalla principal, en chico, y tocar
  un objeto ahí lo usa. Se esconde mientras se ve toda la pantalla táctil, con un menú del juego abierto y si tu
  distribución de paneles no tiene panel de objetos rápidos. Se mueve y se cambia de tamaño en **Personalizar
  controles y HUD**. Se prende y se apaga al momento, también en medio de una misión, y no baja los FPS.

## 1.0.1

Tu librería de código sigue sirviendo: no hace falta crearla de nuevo.

La 1.0.1 arregla problemas que nos contaste después de la 1.0 y suma algunas de tus sugerencias. Sus primeros arreglos
también se probaron en nuestros teléfonos (Mali-G57, Mali-G52 y Adreno 830); lo demás, por ahora solo en una PC: donde una
línea dice "debería", cuéntanos cómo te va en el tuyo (en el Discord o en un issue, con el registro).

- **PowerVR GE8300, GE8320 y otras GPU PowerVR Rogue:** la 1.0 se cerraba en cada inicio después del primero: armaba en
  segundo plano los shaders que ya habías visto, y el driver de estas GPU se cae cuando se arman shaders en dos lugares a
  la vez. Estas GPU vuelven a la forma de la 0.1.9.2: de a uno, cuando aparecen por primera vez, sin nada en segundo
  plano. Eso debería terminar con los cierres; el tirón corto la primera vez que aparece un efecto vuelve a ser como en la
  0.1.9.2. Las PowerVR BXM siguen como en la 1.0 (Discord).
- **GPU PowerVR BXM que se cerraban a los diez minutos** ([#31](https://github.com/khorne-hub/4u-native/issues/31),
  Discord): en estas GPU la pantalla superior llega a la pantalla del teléfono por una copia enderezada, y dibujarla
  empezaba con un borrado que nunca se veía. El driver de las PowerVR B-Series armaba un shader para ese borrado en cada
  cuadro y se quedaba con algo de memoria cada vez, hasta que Android no le dejaba a la app mapear más (las entradas de
  mapa del registro, unas 7.000 más por minuto). La copia ya no borra, y la imagen es la misma (comprobado en una PC,
  píxel por píxel). No tenemos un teléfono PowerVR: cuéntanos si los cierres se fueron, con el registro.
- **La app se cerraba durante el armado en el teléfono** (cerca del 10 %, en "Traducir el código del juego"): el menú de
  opciones, abierto detrás del armado, se caía mientras el juego estaba en segundo plano y se llevaba el armado con él.
  Los menús ya no se dibujan mientras la ventana del juego está oculta, lo que debería arreglarlo (Discord).
- **El armado se pausaba por "muy caliente" con el teléfono fresco:** algunos teléfonos avisan que están calientes sea
  cual sea su temperatura real. Ahora el armado también mira la temperatura de la batería (y el margen térmico desde
  Android 11): con la batería fresca sigue, más despacio, en vez de pausarse, y una batería a 47 °C o más lo sigue
  pausando. Un teléfono que de verdad está caliente se pausa como antes. **Compartir registro** ahora incluye el último
  armado (Discord).
- **"Vuelve a hacer la librería en la PC (paso 3 de la guía)":** la pantalla de error y la página **Mods** ahora llevan a
  engranaje, **Sistema**, **Código del juego**, **Crear el código del juego** (la herramienta de la PC sigue siendo la otra
  forma), y la pantalla de error tiene un botón **Crear el código del juego**: cuando la librería está hecha, **Jugar**
  arranca el juego (Discord).
- **Packs HD de texturas enteros** ([#56](https://github.com/khorne-hub/4u-native/issues/56)): la 1.0 abría cada archivo del pack al empezar (una pantalla negra
  larga) y leía cada textura en el hilo de dibujo la primera vez que aparecía (el juego casi se detenía). Ahora al empezar
  solo se lee la lista del pack, y dos hilos propios leen las texturas mientras el juego sigue: una textura se ve a calidad
  normal un momento y después pasa a HD. Probado en una PC con un pack de prueba de 380 texturas; un pack real debería
  comportarse igual. Las texturas HD siguen ocupando memoria del teléfono.
- **Barras y bloques de colores con el bloom en GPU Adreno 6xx con el driver Vulkan 1.1 (1.1.128)**
  ([#32](https://github.com/khorne-hub/4u-native/issues/32), Discord): la causa probable son las pasadas chicas del bloom, que empezaban limpiando una parte de la
  imagen; estos drivers más viejos parecen dibujar mal los bordes de esa parte. En las GPU Adreno con un driver Vulkan 1.1
  ahora cargan la imagen en su lugar (la misma imagen, un poco más de tráfico de memoria). Esto debería quitar las barras.
  El bloom queda activado como lo tengas. No tenemos un teléfono así: cuéntanos si desaparecieron.
- **El notch en Android 9 y 10** ([#60](https://github.com/khorne-hub/4u-native/issues/60)): ahora el juego también se dibuja debajo de un notch o un agujero de
  cámara en esas versiones, como ya lo hacía desde Android 11, así que debería llenar la pantalla.
- **Arco con fijar objetivo** ([#58](https://github.com/khorne-hub/4u-native/issues/58)): con el objetivo fijado, un arco tensado giraba al cazador hacia el monstruo
  en cada cuadro, así que solo podía caminar derecho hacia él. Ahora el cazador gira hacia el monstruo cuando aprietas
  **X** y cuando disparas; mientras caminas con el arco tensado, la palanca decide la dirección. Las ballestas funcionan
  igual. Todavía sin probar en una cacería.
- **La cámara de fijar objetivo y los monstruos voladores** ([#62](https://github.com/khorne-hub/4u-native/issues/62)): la cámara seguía la altura de un monstruo en
  el aire hasta arriba; ahora solo se inclina hacia arriba hasta cierto punto (unos 17°, de a poco), así que tu cazador y
  el suelo siguen a la vista. Todavía sin probar en una cacería.
- **Salas públicas:** cuando el lobby por defecto no da una lista, el aviso ahora dice que lo mantienen jugadores y a
  veces se cae, o que esta red lo bloquea, en vez de pedirte revisar una dirección que nunca escribiste. Las salas por
  dirección siguen funcionando (Discord).
- **El juego detrás del menú de opciones se ponía negro** a los pocos segundos de abrir el menú (desde la 1.0, en todas
  las páginas y en el editor de controles): la app soltaba la última imagen del juego mientras el juego esperaba detrás
  del menú. Ahora la conserva, así que el juego sigue a la vista ahí. En la página **Color** el juego alrededor del panel
  no se oscurece y el panel es translúcido, así ves cada cambio mientras lo haces. Probado en un teléfono con Mali-G52.
- **El modo de pantalla única en pantallas anchas, y sus placas** ([#57](https://github.com/khorne-hub/4u-native/issues/57),
  Discord): en una pantalla más ancha que 16:9, los menús que nuestro modo de pantalla única dibuja arriba podían mostrar
  una lista estacionada al costado (la del mostrador de misiones). Ahora, siempre que la imagen es más ancha que la
  pantalla de la consola, se recortan a su ancho, como los recortaba la consola; en una pantalla 4:3 no cambia nada.
  Las placas de la pantalla táctil y las preguntas de sí o no ahora van donde no tapan nada: en la caja de objetos y en la de equipo, las placas de confirmar y volver quedan a la
  izquierda de la grilla, y una pregunta (como "¿Vender por 500z?") va abajo a la izquierda con Sí / No encima; en el
  mostrador de misiones, "¿Elegir esta misión?" va debajo de la lista con Sí / No uno al lado del otro dentro de su
  recuadro, sin tapar la ficha de la misión; en la Tienda del gremio, la pregunta de compra va abajo a la izquierda. El contador de páginas de la
  cantina ya no tapa la descripción, y el panel de Costo de la cocina al aire libre se dibuja delante de su papel. El
  mapa del mundo, el del pueblo y el de la cacería siguen en la pantalla táctil, como antes: se usan tocando. En un menú
  lleno, algunas de sus partes (la ficha de la misión en el mostrador, por ejemplo) podían dibujarse sin mover, al
  tamaño del juego, debajo de las placas: a nuestro modo se le acababa el lugar para moverlas. Ahora le pide más lugar
  al juego. Probado en una PC en inglés y en español en 4:3, 16:9 y 20:9, y en teléfonos 4:3, 20:9 y 20,5:9 (el
  mostrador de misiones, la caja de objetos y la de equipo, la cantina); lo demás debería verse igual en un teléfono.
- **El mapa de la zona en una expedición** ([#65](https://github.com/khorne-hub/4u-native/issues/65)): movido en el
  editor, el mapa dejaba atrás tu flecha, los íconos de los monstruos y la hiedra de algunas zonas. Ahora se mueven
  juntos. Probado en una PC.
- **El dibujo usa menos CPU:** la parte del dibujo que corre en el procesador hace el mismo trabajo en menos tiempo (los
  programas de vértices que la librería de código no trae, el caché de vértices, la búsqueda de pipelines, y ya no se
  envía trabajo vacío por una pantalla táctil oculta). En un teléfono con Mali-G52, en el campo, el hilo del dibujo usó
  cerca de un 3 % menos de CPU, y con el teléfono ya caliente y su procesador más lento, se mantuvo en 59,8 FPS donde
  antes bajaba a 55,5. La imagen es la misma (145 capturas en una PC, ni un píxel distinto).
- **Hacha cargada corriendo** (Discord): con los controles táctiles, X + A corriendo (un toque en el medio de la píldora de
  ataques) no hacía nada con el hacha cargada enfundada desde la 0.1.9: los controles soltaban la R de la carrera, y el
  juego desenfunda el hacha cargada directo en modo hacha solo con R + X + A. Ahora una carrera que ya lleva un momento
  mantiene la R durante X + A, como una R apretada en un mando, con todas las armas (la gran espada se cubre desde la
  funda, como con un mando); una carrera que recién empieza sigue soltando la R, para que la gran espada no se cubra sin
  querer. Probado en una PC; todavía no en una cacería en un teléfono.
- **Glaive insecto: R y deslizar hacia A o X solo hacía R** (Discord): en el diseño de emulador no se seguía el pulgar que
  se deslizaba, y en el diseño propio del port la R se soltaba al llegar a los ataques. Ahora deslizar entre botones deja
  los dos apretados (abajo).
- **Más detalle en el registro:** cuando la GPU deja de responder ("device lost"), el registro ahora lo dice con palabras
  claras ([#61](https://github.com/khorne-hub/4u-native/issues/61)).

**Lo nuevo de la 1.0.1, por tus sugerencias**

- **Tu imagen es todo el control** (Discord): con tu PNG en un control, solo se dibuja tu PNG, sin el disco, el aro, la
  letra ni el brillo del port; apretado, la imagen se achica y se oscurece un poco. Ahora todo control que ubica el editor
  acepta imagen: la palanca (base y centro aparte: **Para: base / centro**), las dos crucetas, el candado de carrera, las
  flechas de la barra de objetos, la píldora de ataques, la banda de la esquina, el pad de menú, los botones de opciones,
  pantalla táctil, pueblo, fijar objetivo y cámara, los botones combinados y todos los del diseño de emulador. Sin imagen
  nada cambia. Antes, pasadas las 48 imágenes las demás no se veían; ahora se guardan hasta 64, y se sueltan las que no
  están en la pantalla.
- **Ocultar los controles con una pulsación larga** (Discord): mantén un dedo quieto en un lugar vacío (sin botón) unos tres
  cuartos de segundo y se ocultan todos los controles táctiles, el engranaje también, para las escenas o capturas limpias;
  hazlo otra vez en cualquier lugar para que vuelvan. Arrastrar la cámara, mantener un botón o un segundo dedo nunca los
  ocultan, y con ellos ocultos arrastrar sigue girando la cámara. Activado por defecto: engranaje, **Controles**,
  **Controles táctiles**, **Pulsación larga oculta los controles**.
- **Deslizar entre botones** (Discord): un pulgar que se desliza de un botón a otro deja los dos apretados, como dos dedos:
  R a A es R + A, R a X es R + X, R a B es R + B, y al volver a R, R sola. Activado por defecto (engranaje, **Controles**,
  **Botones en la pantalla**, **Deslizar entre botones: los dos apretados**); apagado, deslizar funciona como en la 1.0.
- **El área táctil de la barra de objetos** (Discord): en el editor, toca la barra de objetos y usa - / + (o pellizca)
  para agrandar o achicar la zona donde un toque usa el objeto y un deslizamiento gira la barra. La barra en sí es la del
  juego y no cambia de tamaño.
- **Suavizado de la cámara** (engranaje, **Controles**, apagado por defecto): el giro de la cámara al arrastrar entra de a
  poco, un poco detrás de tu dedo; el giro llega entero.
- **Límite de FPS desde 15** (Discord): se suman 15, 20 y 25. 15 y 20 van tan parejos como 30 en una pantalla de 60 Hz;
  25 es menos parejo. El juego mantiene su velocidad; solo dibuja menos cuadros. La línea de cada minuto del registro dice
  el límite y cómo se repartieron los cuadros.
- **Empezar de cero en el armado en el teléfono** (Discord): después de una creación cortada, cancelada o fallida,
  **Empezar de cero** borra lo que dejó (sus archivos de trabajo y el registro desde donde sigue), así la próxima vez
  **Crear** empieza desde el principio. Pregunta antes, y deja las herramientas descargadas salvo que elijas borrarlas
  también. **Borrar las herramientas** ahora deja la pantalla limpia, y el registro del armado anota el calor del teléfono
  al empezar y en cada etapa. Todavía sin probar en un teléfono.
- **Color** (Discord): engranaje, **Gráficos y audio**, **Color**, un filtro propio: tono, temperatura, tinte, brillo,
  contraste, saturación y gamma, todo en 0 (sin cambio) por defecto, y **Restablecer el color**. Cada cambio se ve en el
  momento mientras el menú está abierto; **Guardar** lo conserva. Cambia la imagen del juego en las dos pantallas, también
  su HUD y sus menús, nunca los controles táctiles ni este menú. En 0 la imagen se dibuja exactamente como antes, y el
  filtro no agrega una pasada propia (en un teléfono con Mali-G57, el dibujo de la pantalla de arriba pasó de 0,255 a
  0,267 ms).
- **Tu propio DLC** (Discord): **Importar DLC y misiones de evento** también trae el DLC que instalaste en Azahar o
  Citra, o tu propio `.cia` descifrado del DLC. La app no descifra nada. El juego usaba el DLC instalado solo en una
  partida que lo había recibido en línea, de un servicio que ya no existe: ahora la app le pone esa marca a todas las
  partidas (**DLC en todas las partidas**, activado por defecto, en la página de DLC y misiones de evento; antes guarda
  una copia de tu partida en `save_backups`). Probado solo con archivos de prueba: cuéntanos cómo te va con el tuyo. Los
  pasos están en el README, **Importar DLC y misiones de evento**.
- **Recolectar todo de un toque**, desactivado por defecto (engranaje, **Juego**, **Recolección**): una recolección en
  un punto (hierbas, hongos, miel, insectos, huesos, minerales...) o un tallado da de una vez todo lo que le quedaba,
  con las reglas del juego: habilidades de recolección y de tallado, piquetas y redes que se pueden romper. Se detiene
  si la bolsa se llena (sale la ventana del juego para cambiar o tirar, y lo demás queda en el punto) o si no puedes
  llevar más de un objeto.
- **Dos ayudas de caza**, incluidas y desactivadas por defecto (engranaje, **Gráficos y audio**, **Pantalla y HUD**):
  **Monstruos siempre en el mapa** muestra los monstruos grandes en los dos mapas desde el principio de la misión, como
  si estuvieran pintados (en las misiones que cazas solo), y **Números de daño** muestra el daño de cada golpe como un
  número que sube sobre el monstruo, chico, mediano o grande y del color que elijas. Las dos funcionan desde la memoria
  del juego: no hace falta volver a armar el código del juego.
- **Barra de vida de los monstruos**, desactivada por defecto (engranaje, **Gráficos y audio**, **Pantalla y HUD**): en
  una misión, una barra fina con el aspecto del HUD de la app, arriba a la derecha de la pantalla de arriba, muestra el
  nombre y la vida de cada monstruo grande con sus números (más tenue mientras está en otra zona). Se mueve y se cambia
  de tamaño en **Personalizar controles y HUD** (arrastrándola; con el asa de su esquina, un pellizco o - / +;
  Restablecer la devuelve a su lugar). Solo lee el juego, así que también anda en las salas.
- **Enviar todo a la caja, también lo del Felyne** (Discord, idea de Dark_Light): con **Enviar todo a la caja** activado
  (engranaje, **Juego**), **Enviar a la caja de objetos** al final de una misión también manda de una vez los objetos de tu
  Felyne y los de tus Felynes; lo que no entra queda en la lista, como siempre. Probado en una PC.
- **Los packs de texturas HD usan menos memoria** ([#56](https://github.com/khorne-hub/4u-native/issues/56)): el pack recibe una parte de la memoria que la
  app da a las texturas, según la RAM de tu teléfono; las texturas de las zonas que dejaste se sueltan después de un rato;
  y una textura que no entra ya no se decodifica una y otra vez (en una PC con el presupuesto de un teléfono de 4 GB, un
  pack de prueba entero pasó de 3903 decodificaciones a 497). En un teléfono de 4 GB con un pack 4x entero, algunas
  texturas pueden quedar como las del juego en vez de dar tirones. Nuevo: engranaje, **Mods y trucos**, **Packs de
  texturas**, **Tamaño de las texturas del pack: Mitad** (apagado por defecto) dibuja las texturas grandes del pack a la
  mitad de su ancho y su alto, un cuarto de la memoria; se aplica en el próximo inicio. Medido en una PC.
- **Generación de cuadros** ([#59](https://github.com/khorne-hub/4u-native/issues/59); opcional, apagada por defecto):
  engranaje, **Gráficos y audio**, **Avanzado**, **Generación de cuadros**. Con el límite de FPS en la mitad de la
  frecuencia de tu pantalla o menos (30 en una pantalla de 60 Hz), la app hace una imagen entre cada dos imágenes de la
  pantalla de arriba del juego, así ves 60. Es propia, para cualquier GPU; el HUD nunca se deforma, y queda apagada en los
  menús del juego, en el título, en este menú y en el editor de controles. Agrega un poco de retraso al control (más o
  menos un refresco de la pantalla), los giros rápidos de cámara pueden dejar manchas en los bordes del cazador y de lo
  que se mueve, y usa tiempo de GPU: si el juego no llega a su límite con ella prendida, se pausa sola (a la tercera,
  queda apagada hasta el próximo inicio). Probada en una consola portátil con Mali-G57 (el juego a 30, 60 mostrados, unos
  4 ms de GPU por imagen hecha a 1200x720); todavía sin medir en teléfonos tipo Mali-G52, donde es probable que se pause
  sola. El contador de FPS muestra "30 FPS (60 mostrados)" cuando anda. Con ella prendida, la app le pide a la pantalla
  el doble del límite de FPS si lo tiene, así que en una pantalla de 120 Hz también anda con el límite en 60; el
  registro dice por qué no se hacen imágenes y cuándo la pantalla cambia su frecuencia.
- **Registros más completos y Compartir registro**, para los problemas que no podemos reproducir: el registro ahora dice
  mucho más del teléfono (versión de Android, procesador, memoria, almacenamiento), de la GPU y su driver, de tus opciones
  y cada cambio, de dónde estás en el juego, de cuando la app pasa a segundo plano, de los avisos de calor y de memoria, y
  los tiempos de los cuadros de cada minuto. El registro de la sesión anterior, que hasta ahora salía vacío, se guarda,
  dos sesiones hacia atrás. **Compartir registro** (engranaje, **Sistema**, **Tu partida**, **Compartir registro**) manda
  las últimas tres sesiones, tus opciones (nombres, claves y contraseñas ocultos), tus mods, los nombres y tamaños de los
  archivos de la carpeta de la app, el registro del armado y los avisos de Android sobre la app, comprimido cuando es
  grande. Nunca incluye tus cuentas, el nombre de tu Wi-Fi, tu ubicación ni tu partida.
- **La misma partida en tu PC y en tu teléfono:** el README ahora explica, cerca del principio, cómo llevar tu partida con
  Google Drive: entre teléfonos sola, y a un emulador en la PC a mano.
- **El cartel de créditos del arranque se cierra al tocar la pantalla** (Discord): sigue apareciendo en cada inicio,
  pero un toque lo desvanece.

- **Hubs: en línea sin abrir puertos** (pedidos desde que los tiene el MHGU): engranaje, **Multijugador**, **Crear un
  hub** y **Entrar a un hub**. Un servidor de hubs lista los hubs y lleva a sus jugadores, así que nadie escribe una
  dirección ni abre un puerto en el router. El servidor predeterminado es el de la comunidad que mantienen jugadores del
  MHGU (no este proyecto): el mismo programa sirve a los dos juegos y mantiene aparte los hubs de cada juego y región (EE. UU. con EE. UU.,
  Europa con Europa; Monster Hunter 4G no tiene). **Servidor de hubs** elige otro, **Comprobar el servidor de hubs** dice
  si responde, y el README explica cómo correr el tuyo. Un hub funciona como una sala: sus cazadores, su chat (el chat
  **Sala**), una contraseña si quieres, y el **Local Play** (juego local) del juego en el Gathering Hall. **Jugar en línea
  con** elige los hubs de esta app, las salas de Azahar y Citra (como en la 1.0) o los dos (como viene; con los dos, un
  hub que crees también recibe a jugadores de Azahar y Citra en la dirección de tu teléfono). Probado en nuestros dos
  teléfonos y una PC en una misma Wi-Fi con un servidor de prueba (dos cazadores en un mismo Gathering Hall: teléfono con
  teléfono, y teléfono con PC en los dos sentidos), y en una PC con el programa del servidor real; todavía no con
  jugadores lejos por internet: cuéntennos cómo les va (el registro tiene una línea por minuto de cada enlace del hub).

Gracias a todos los que mandaron registros, capturas, videos e ideas. El armado en el teléfono es idea de Klark231.

## 1.0

Tu librería de código sigue sirviendo: no hace falta crearla de nuevo.

La 1.0 se probó en una PC y en nuestros teléfonos (Mali-G57, Mali-G52 y Adreno 830), pero no todo en un teléfono: donde una
línea dice "debería", cuéntanos cómo te va en el tuyo (en el Discord o en un issue, con el registro).

**Lo nuevo de la 1.0**

- **Un menú de opciones nuevo:** seis secciones a la izquierda, **Controles**, **Gráficos y audio**, **Juego**,
  **Multijugador**, **Mods y trucos** y **Sistema**, con **Créditos y licencias** debajo. La página de cada sección tiene sus
  opciones principales, y el resto está un nivel más abajo (**Controles táctiles**, **Mando**, **Pantalla y HUD**,
  **Avanzado**, **Entrar a una sala**...). La explicación de cada fila está detrás de su **?**. Tus opciones conservan sus
  valores; solo cambiaron de lugar: **Pantalla** ahora es **Gráficos y audio**, **Pantalla y HUD**; las **Comodidades** están
  en **Juego**; **Opciones del menú** es **Sistema** (con **Tu partida** para las carpetas, **Importar partida**,
  **Exportar partida** y **Compartir registro**).
- **Crear el código del juego en el teléfono, sin PC:** en la pantalla de la carpeta del juego, **Crear en este teléfono**
  cuando falta la librería o es de otra versión, y después en el engranaje, **Sistema**, **Código del juego**, **Crear el
  código del juego**. Incluye el mod de código de tu carpeta `mods` (u otro, o ninguno), descarga sus herramientas la
  primera vez (unos 100 MB: Python desde python.org y Zig desde PyPI; nunca nada del juego) y sigue en segundo plano, más
  despacio cuando el teléfono está caliente y en pausa cuando está muy caliente o con poca batería; si se corta, sigue desde
  donde quedó: **Seguir** vuelve directo a compilar los archivos que faltan, sin volver a analizar ni traducir el código
  del juego (en menos de un segundo en una RG406V; en un Galaxy S25 Ultra caliente, 71 veces en 0-2 s, donde traducirlo
  todo tarda unos 70 s). Una entrada rota en la caché del compilador ahora se vacía y se vuelve a compilar en vez de
  frenar el armado (visto y arreglado en el Galaxy). Una librería de un armado que se cortó puede ser distinta byte a byte
  de una hecha de una vez, en una función muy grande (un límite del compilador), y anda igual. Dentro de la app un armado
  entero tardó 32 minutos en una RG406V (Mali-G57; de nuevo con la APK de esta versión) y unos 92 minutos en un Galaxy S25
  Ultra que paró 72 veces por calor;
  los dos crearon la misma librería, y con ella el juego anda en Val Habar a 60 FPS. En un teléfono de gama baja debería
  tardar unas 2 horas. Idea de Klark231.
- **Un modo de pantalla única propio:** los menús de la pantalla táctil dibujados en la de arriba por el propio juego, en
  todos los idiomas, español incluido: el menú de título, los mostradores y listas de misiones, la cantina, las tiendas, los
  menús de los Felyne, las páginas de ayuda y las preguntas de sí o no. Activado por defecto, también al actualizar
  (engranaje, **Gráficos y audio**, **Pantalla y HUD**); con el juego de EE. UU. la pantalla táctil arranca oculta y su
  botón la vuelve a mostrar para el mapa del pueblo, el mapa del mundo, el teclado y la creación del personaje. Queda
  apagado mientras haya un mod de código activo (el mod de jM5557, Heavenfall). Basado en el modo de una pantalla de
  Heavenfall, de popzol y BlitzWOLF, sin sus cambios al juego. Probado en inglés y en español en una RG406V y un Galaxy
  S25 Ultra (título, partidas, mostrador y listas de misiones, menú START, bolsa, caja de objetos); la cantina y la
  herrería todavía no se probaron en un teléfono.
- **Perfiles de controles:** 10 espacios para tus diseños táctiles, cada uno con todo: botones, HUD, el lugar del contador
  de FPS, los botones que quedan apretados y las imágenes. Cada uno es el diseño propio del port o uno **de emulador** (A,
  B, X e Y en rombo, la cruceta, los gatillos, START y SELECT, cada uno aprieta solo su botón). En el editor, **Perfil**, o
  engranaje, **Controles**, **Perfiles de controles**. Tu diseño de antes es el perfil 1, sin cambios. Diseño de tabarong.
- **Botones que quedan apretados** (**Mantener** en el editor), **tus propias imágenes en los botones** (**Imagen** en el
  editor, o **Controles**, **Controles táctiles**, **Imágenes de los botones**), el **contador de FPS** arrastrado a
  cualquier lugar en el editor, y una **palanca flotante**, desactivada por defecto (**Controles**, **Controles
  táctiles**). Probado en el port de MHGU en un teléfono; aquí debería funcionar igual: avísanos si algo no anda bien.
- **Chat y amigos:** engranaje, **Multijugador**, **Chat** y **Amigos**. El chat **Sala** es el propio de la sala (también lo
  leen los jugadores de Azahar); **General** (MH4U) y **Global** (los dos ports) y los mensajes privados con amigos pasan por
  relés públicos de Nostr, solo después de que actives el chat en línea, sin cuenta ni servidor nuestro: eres un código de
  amigo creado en tu teléfono. Silenciar y bloquear son solo tuyos, y hay un límite contra el spam. Los dos chats empiezan
  apagados: hasta que actives **Chat de la sala** o **Chat en línea**, arriba en **Chat**, no hay botón del chat ni nada del
  chat sobre el juego, y los mensajes propios de la sala se ven como antes (**Mensajes de la sala sobre el juego**). Con un
  chat activo, un botón de chat sobre el juego muestra las líneas nuevas. Probado entre un teléfono y una PC; entre dos
  teléfonos debería funcionar igual.
  Diseño de tabarong.
- **Contraseñas de sala:** en **Entrar a una sala**, **Contraseña**, **Generar una contraseña** crea una, y **Compartir esta
  sala en el chat** le manda la sala a un amigo, que entra con un toque. Al entrar a una sala con el chat de la sala activo,
  un cartel te recuerda ir al **Local Play** del Gathering Hall.
- **Juego cruzado con Azahar y Citra,** dicho claro: las salas son las mismas, todos necesitan la actualización 1.3.0, y un
  cazador de la sala que juega otro juego aparece marcado (no puede llegar a tu Gathering Hall). Mira **Multijugador**,
  **Jugar con emuladores**.
- **Efectos:** engranaje, **Gráficos y audio**, **Efectos** apagado deja afuera los efectos de partículas del juego (golpes,
  chispas, fuego, alientos, polvo, lluvia), al momento: más rápido donde hay muchos, pero también desaparecen los efectos que
  avisan de un ataque.
- **Packs de texturas HD:** los packs hechos para Azahar y Citra cargan desde una carpeta `textures` en la carpeta de tu
  juego (texturas PNG). Cada textura ocupa memoria del teléfono: un pack grande puede cerrar el juego en un teléfono con
  poca RAM. Probado con un pack de prueba en la PC; un pack real debería cargar igual.
- **Borrar la caché de shaders** (engranaje, **Gráficos y audio**, **Avanzado**): para una imagen que muestra algo mal
  después de actualizar el driver de la GPU, el próximo inicio los vuelve a compilar, y un cartel chico dice cuánto falta.
- **PowerVR:** cuando la app tiene que pasar a su forma más lenta y segura de mostrar las pantallas, un cartel dice por qué
  bajaron los cuadros por segundo.
- **Resolución 3D:** su ayuda explica por qué no hay 55 % ni tamaño exacto (la imagen solo puede ser un número entero de
  veces la pantalla de la consola) y que el HUD es tan nítido como esa resolución.
- **Un teclado y un ratón en el teléfono:** mientras los dos están conectados, **Controles**, **Teclado y ratón**,
  **Asignación de teclas** cambia cada tecla, y un clic izquierdo en la imagen del juego captura el ratón para girar la
  cámara (Escape lo suelta); un clic en la pantalla táctil o en un control táctil sigue siendo un toque ahí. Probado en una
  RG406V con un teclado y un ratón virtuales; un ratón real en una misión debería andar igual.
- **Arcos y ballestas con el fijado:** con el fijado activado, tensar el arco y disparar la ballesta giran al cazador hacia
  el monstruo que sigue, como en el port de MHGU. Debería ayudar; todavía sin probar en una cacería con un monstruo.
- **Se acabó el doble toque en la cámara:** uno sin querer en plena pelea la giraba. El botón de la cámara (L) la sigue
  centrando.
- **Menús:** dos opciones en **Botones en la pantalla**: **L y R en los menús** (las pestañas del pad de menú, activadas) y
  **Cruceta en los menús** (desactivada: el pad de menú ocupa su lugar, como antes).
- **Mandos:** un mando que manda A, B, X e Y sin que Android los liste se vuelve a agregar con su primer botón, así el juego
  lo lee, como en el port de MHGU; y el registro lista todos los dispositivos de entrada.
- **Enviar todo a la caja:** al terminar una misión, la opción del juego de enviar a la caja de objetos manda todas las
  recompensas de una vez; lo que no entra queda en la lista. Apagado por defecto: engranaje, **Juego**, **Enviar todo a la
  caja**. Probado en una misión de rango bajo en una RG406V. Idea de Alfonso.
- **Importar DLC y misiones de evento** (engranaje, **Mods y trucos**, **DLC y misiones de evento**): trae las misiones de
  evento que ya tienes, de un emulador o de una copia de tu consola. La app no incluye ninguna: las traes tú, bajo tu
  responsabilidad.
- **Acceso directo en el inicio** (engranaje, **Sistema**): el juego en tu pantalla de inicio con la imagen y el nombre que
  elijas.
- **Verificar archivos del juego** (engranaje, **Sistema**, **Tu partida**): lee el juego y su actualización enteros y dice
  claro qué falta, qué está cortado, qué cambió o es de otra versión o región (USA 1.3.0, Europa 1.1.0, el juego base solo,
  MH4G), si la copia parece modificada (un repack), si la librería del código y su `.id` corresponden a esta versión y son
  del mismo armado, qué mods de código están activos o chocan, si la partida tiene sus datos extra, y qué hacer. Corre de
  fondo con su progreso y **Cancelar**, y la lista completa va al registro para quien te ayude. No cambia ni descarga
  nada: con la app solo van sumas de control.
- **Mods:** la página **Mods** nombra los mods de código que no van juntos; la pantalla de error dice claro cuando una
  librería viene de otra herramienta, de dos armados distintos (`.so` e `.id`) o de otro armado de un mod; se usa el
  `exheader.bin` propio de un mod de código. Los archivos y carpetas escritos con otras mayúsculas (`Data` por `data`) ahora
  reemplazan los del juego, y **Agregar un mod** encuentra el mod más adentro de un zip (también con la forma
  `luma/titles` de Luma). La carpeta `mods` de la carpeta del juego se busca igual de adentro: un mod que solo se encuentra
  así entra desactivado, y la página **Mods** lo dice; actívalo ahí.
- **Heavenfall** debería poder crearse ahora como un mod opcional que consigues tú, por su ruta de la actualización 1.3.0 y
  por la ruta 1.0 de su instalador web. Solo se probó con un sustituto hecho por nosotros, nunca con el mod real:
  cuéntanos. Su armadura de capas viene con él. Exporta tu partida antes de probarlo.
- **Trucos como los escriben las listas:** tabulaciones, códigos escritos juntos, comentarios después de los códigos, notas
  de CTRPF y archivos con marca UTF-8 ahora cargan. Un truco que escribe en el código del juego se puede convertir en un mod
  de código (**Trucos**, selecciónalo, **Hacer un mod de código**), que se incluye en tu librería.
- **El juego europeo (1.1.0)** debería funcionar también, con sus propios mods y trucos (no tenemos una copia europea para
  probarlo). **MH4G** se reconoce pero todavía no se puede usar.

Gracias a tabarong por los diseños de los perfiles de controles, el chat y las contraseñas de sala, a Klark231 por la idea
de crear el código del juego en el teléfono, a popzol y BlitzWOLF por el modo de una pantalla de Heavenfall, la base del
nuestro, y a Alfonso por mandar todas las recompensas de una vez.

**Arreglos y más**

- **Munición con L mantenida:** un paso de la munición o de la capa con **L** mantenida debería volver a quedarse con la
  munición que elegiste (volvía a la anterior; visto en un Moto g06 con una ballesta ligera, Discord).
- **Fijar objetivo en otra zona:** se queda activado sin un monstruo que seguir (otra zona, un carro al campamento) y vuelve
  a seguir apenas aparece uno, como en el port de MHGU; el botón, el clic de la palanca derecha de un mando y el final de la
  misión lo siguen apagando (visto en un Moto g06).
- **Un botón propio para fijar objetivo:** en una misión, un toque en el botón nuevo **Fijar objetivo** (a la izquierda
  del botón de la cámara, L) hace que la cámara siga girando hacia el monstruo hasta que lo vuelvas a tocar, como en el
  port de MHGU. No aprieta ningún botón del juego, así que mantener **L** vuelve a funcionar como la **L** del juego, por
  ejemplo **L** + **X** / **B** para cambiar la munición de una ballesta (Discord). Se mueve en el editor del diseño, o se
  oculta: engranaje, **Controles**, **Botones en la pantalla**, **Botón de fijar objetivo**. Con un mando se sigue
  fijando con el clic de la palanca derecha.
- **Teclado:** jugando con la pantalla táctil, el teclado del menú se abre con el teclado de tu teléfono ya visible, como
  en el port de MHGU.
- **Samsung DeX** ([#40](https://github.com/khorne-hub/4u-native/issues/40)): al maximizar la ventana, el juego se
  reiniciaba una y otra vez. Ahora la ventana puede cambiar de tamaño sin reiniciar, lo que debería arreglarlo (no
  tenemos un equipo con DeX para probarlo: cuéntanos).
- **Adreno 610 trabado en 0 FPS** ([#47](https://github.com/khorne-hub/4u-native/issues/47)): las GPU Adreno con drivers
  Vulkan 1.1 más viejos vuelven a mostrar la imagen como en la 0.1.9 (la 0.1.9.1 lo había cambiado para ellas). Y si el
  driver de la GPU del teléfono deja de responder, el juego ya no se congela: se cierra con la pantalla de error, desde
  donde puedes compartir el registro.
- **Rayas de colores en un Adreno 619** (Moto G34, Discord): vuelve el mínimo de 3x de la resolución 3D para esa GPU con
  su driver del sistema, lo que debería quitarlas. **Corrección de Adreno** lo desactiva.
- **PowerVR** ([#48](https://github.com/khorne-hub/4u-native/issues/48), Discord): los shaders que ya viste se vuelven a
  armar en segundo plano al empezar, de a uno, como en el port de MHGU, así que los tirones cortos en cada efecto nuevo
  deberían ser mucho menos frecuentes después de tu primera sesión. Un PowerVR BXM que se cerraba en cada arranque
  debería arrancar ahora. Los PowerVR más viejos que mostraban pantalla negra con sonido ahora dibujan el 3D a lo máximo
  que permite su GPU: la fila de la resolución 3D lo dice, por ejemplo "100 % (5x) · 4x".
- **Sesiones largas en un PowerVR BXM** ([#31](https://github.com/khorne-hub/4u-native/issues/31)): `log.txt` ahora dice
  qué es lo que crece hasta que el juego se cierra, y cerca del límite del sistema la app pasa a una forma más lenta pero
  más segura de mostrar las pantallas. Puede ayudar; un registro de una sesión larga nos dirá más.
- **HUD en los bordes de la pantalla:** los medidores de las armas debajo del filo (los frascos de la Charge Blade, los
  de las otras armas), el Frenesí y la munición de una ballesta ahora se mueven con el resto del HUD (Discord).
- **Más detalle en el registro:** después de un cierre dentro del driver de la GPU, el nombre del hilo y las líneas de
  error del propio sistema (Discord); la línea de rendimiento de cada minuto ahora trae el estado de temperatura del
  teléfono y la velocidad del procesador, para saber si un bajón viene del calor del teléfono
  ([#50](https://github.com/khorne-hub/4u-native/issues/50), Discord); y una imagen equivocada durante un solo cuadro
  deja líneas en el registro (Discord).
- **La herramienta de la librería en la PC:** su ventana ya no se cierra enseguida. Avisa si la descarga no se
  descomprimió antes, y siempre espera para que puedas leer sus últimas líneas (Discord).
- **Títulos de las ventanas para elegir:** el título entra entero en una pantalla 4:3, con su rombo y su **?**: se achica
  si hace falta, en vez de cortarse.
- **El engranaje y los menús del juego:** con el modo de pantalla única (o el de un mod de código) en una pantalla 4:3, el
  engranaje de opciones espera en la esquina de abajo a la izquierda mientras un menú del juego está en la pantalla de
  arriba, en vez de taparlo; un engranaje que moviste queda donde lo pusiste.
- **Los botones táctiles y los menús del juego:** con el modo de pantalla única (o el de un mod de código), mientras un menú
  del juego está en la pantalla de arriba (la caja de objetos, la bolsa, una tienda), un botón táctil con la mitad de su
  imagen o más encima del menú se dibuja tenue para que el menú se lea entero; en un teléfono 20:9 los botones de la derecha tapaban la última
  columna de la caja de objetos. Siguen funcionando igual y nada se mueve.
- **Importar partida desde la PC** (Discord): una partida de Azahar, Citra, Checkpoint o JKSM entra desde la carpeta que
  elijas: la carpeta entera del emulador, su `sdmc`, la carpeta `data` o la del título de la partida, o la carpeta de la
  herramienta de copias. Una partida europea iba a donde el juego de EE. UU. nunca mira, así que tu cazador no aparecía:
  ahora una partida de la otra región (o del MH4G japonés) se rechaza con un mensaje que nombra los dos juegos, igual que
  un archivo de cazador cortado o uno sin su archivo `system` cuando todavía no tienes partida. Las tarjetas de gremio,
  misiones de evento y Felyne que están junto a la partida de un emulador también vienen (antes nunca venían). Después
  del reinicio un aviso dice qué se trajo, y **Compartir registro** incluye la última importación. No pudimos reproducir
  la pantalla negra después de importar: si te sigue pasando, mándanos el registro.
- **README:** la instalación en resumen, la herramienta desde el **Source code (zip)** de la misma versión que tu APK,
  cómo pasarte desde una copia de otra página sin perder tu partida, más filas en *Si algo sale mal*, el botón Fijar
  objetivo, y para la 1.0: crear el código del juego en el teléfono, el modo de pantalla única, jugar en línea paso a paso,
  chat y amigos, juego cruzado, importar las misiones de evento, tener tu partida en la nube con una app de
  sincronización, los packs HD y los lugares del menú nuevo.

## 0.1.9.2

Tu librería de código sigue sirviendo: no hace falta crearla de nuevo.

- **Botones combinados en un mando:** cada botón combinado puede ir en un botón del mando (L3, R3, SELECT, Guide, Misc,
  las paletas o el panel táctil): engranaje, **Controles**, **Mando**, **Botones combinados**, una fila que se ve con un
  mando conectado. Una sugerencia de un jugador en Discord.
- **Más detalle en el registro para teléfonos lentos** ([#43](https://github.com/khorne-hub/4u-native/issues/43)):
  `log.txt` ahora dice cuánto lleva armada la lista de shaders del juego mientras se arma, y cuánto tardó, y tiene una
  línea de rendimiento por minuto.
- **El mod de una sola pantalla** está hecho para el juego de América en inglés: con el juego en otro idioma sus menús se
  superponen ([#30](https://github.com/khorne-hub/4u-native/issues/30)). Ahora el README lo dice.

## 0.1.9.1

Tu librería de código sigue sirviendo: no hace falta crearla de nuevo.

- **Arreglado el parpadeo con la pantalla táctil oculta** (cuadros claros, oscuros o rotos cada pocos segundos que
  paraban al mostrar la pantalla táctil) en GPU con drivers gráficos más viejos, como Mali-G71 y G72, y en PowerVR: ahí la
  pantalla de arriba llega ahora siempre de la misma forma a la pantalla del teléfono. Las GPU Mali y Adreno con drivers
  recientes no cambian.

## 0.1.9

Tu librería de código sigue sirviendo: no hace falta crearla de nuevo.

- **Correr con la palanca:** empújala más allá de su borde para correr, y levanta el pulgar sobre el círculo del candado,
  encima de ella, para seguir corriendo; volver a tocar la palanca o el círculo lo corta. El círculo se mueve y cambia de
  tamaño en el editor del diseño. Desactivado, un botón **Correr** corre mientras lo mantienes.
- **Arcos y ballestas:** un toque en apuntar deja la mira puesta hasta el próximo toque; mantén y desliza para apuntar.
  **Apuntar con giroscopio** (desactivado por defecto), con su sensibilidad, gira la mira al girar el teléfono.
- **Pad de menú:** en los menús del juego aparece un pad chico bajo el pulgar derecho, con L y R encima, en lugar de la
  cruceta chica de los menús. Las recompensas de la misión y la Caja de recompensas cuentan como menú, y la cruceta de
  cacería se aparta mientras se ve el pad.
- **Fijar objetivo:** se fue el candado junto al ícono de objetivo, que no respondía; un aro dorado alrededor del ícono
  muestra que está fijado.
- **Pantalla negra con la música del menú en algunas GPU Mali viejas:** cuando los gráficos del teléfono rechazan la forma
  habitual de mostrar la imagen, la app ahora pasa sola a otra, y `log.txt` dice más sobre los gráficos del teléfono.
- **Imagen:** las escenas vuelven a verse nítidas; se detectan las texturas que el juego reescribe (se acabaron la ropa con
  el dibujo anterior al crear el personaje y el suelo o el cielo equivocados); las sesiones largas usan menos memoria para
  las texturas, así siguen cargando en teléfonos de 3-4 GB; 30 fps estables en teléfonos que pasan la pantalla a 30 Hz.
- **Otras GPU:** los drivers Vulkan 1.1 más viejos reciben shaders que aceptan; en Adreno el mínimo de 3x es solo para
  drivers anteriores a 1.1.128, y **Corrección de Adreno** lo apaga; los teléfonos de la clase Adreno 610 empiezan con los
  ajustes livianos; PowerVR y otras GPU ya no dibujan sobre una imagen que todavía está en pantalla.
- **Carpeta de partidas** (Opciones del menú): guarda tu partida en una carpeta que una app de sincronización comparta con
  tus otros dispositivos. El MHGU para Android puede compartir la misma carpeta.
- **Importar partida** tiene **Elegir carpeta** y encuentra solo las carpetas de los emuladores. Una importación nunca borra
  tu partida anterior antes de que la nueva esté en su lugar.
- **Comer y beber más rápido:** dos trucos, apagados, como en el port del MHGU. **Comodidades** en Trucos, según los mods
  QOL de jM5557: mantener A para recolectar, moverse corta la pose, B cancela el afilado, recompensas sin tiempo.
- **Jugar con otros:** viene puesto un lobby de la comunidad, los lobbies que escribes se recuerdan (la × quita uno), y la
  primera vez en línea un cartel dice a qué servidor se conecta.
- **Jugando solo,** el juego espera mientras las opciones o el editor del diseño están abiertos.
- **Botones de GitHub y Discord** junto a Guardar: abren la página del proyecto y el Discord de la comunidad (preguntan
  antes).
- **Avisos:** como mucho una vez al día la app busca una versión nueva (**Buscar actualizaciones** lo apaga), y una copia
  que no es la oficial lo avisa.
- Además: correr y tocar la cámara en una aldea ya no abre el mapa del mundo del mod de una sola pantalla (L y R juntos sí);
  un pulgar que cae en la palanca toma la palanca; en la pantalla de error la vuelta a los mods del último inicio funciona
  con un toque, también para un mod de código que la app no puede cargar; el panel del editor se mueve y se achica; opción
  de 240 fps.

## 0.1.8

- **Arreglada una franja de colores equivocados en el borde de arriba** con resoluciones 3D bajas (modo gama baja, 50 %): el
  juego nunca dibuja la primera fila de la pantalla de arriba, que a 1x se veía como una línea entera.

## 0.1.7

- **Arreglada la pantalla negra con "No game folder at /game"** en teléfonos donde Android no le da a la app una carpeta
  externa (por ejemplo un Redmi Note 8): el juego ahora lee su configuración de la misma carpeta donde la guarda la pantalla
  de la carpeta del juego.
- **GPU Adreno con driver Vulkan 1.1** (por ejemplo la Adreno 630 del Galaxy S9): su driver dibuja mal la imagen 3D por
  debajo de 720 líneas (franjas de colores), así que ahí la resolución 3D es de 3x como mínimo.

## 0.1.6

- **GPU PowerVR:** con la 0.1.4 se podía jugar, pero al volver a entrar se cerraba otra vez: el compilador de shaders de la GPU
  también fallaba cuando la app armaba sus shaders guardados en un segundo hilo. Ahora cada shader se arma en un solo hilo la
  primera vez que hace falta.

## 0.1.5

- **Arreglada la página de botones combinados** (engranaje, Controles, botones en pantalla, Botón 1-6): no mostraba nada.

## 0.1.4

- **GPU PowerVR** (por ejemplo la GE8300 del Helio A22): el juego se cerraba a los pocos segundos de iniciar, cuando el
  propio compilador de shaders de la GPU fallaba con el shader más grande de la app. Ahí ya no se arma ese shader; cada
  shader se arma la primera vez que hace falta, así que un efecto nuevo puede dar un tirón una vez. Sin probar en un
  teléfono PowerVR: cuéntanos cómo te va.

## 0.1.3

- **Arreglado el cierre al iniciar que la 0.1.2 todavía tenía en algunos teléfonos con driver gráfico Vulkan 1.1** (por
  ejemplo teléfonos con Mali-G57 y chip Unisoc). Tu librería de código sigue sirviendo.

## 0.1.2

- **Arreglado el cierre justo después de iniciar en teléfonos cuyo driver gráfico es Vulkan 1.1** (por ejemplo algunos
  Adreno 730): la 0.1.1 pasaba la pantalla negra y se cerraba en el primer cuadro. Tu librería de código sigue sirviendo.
- **Arreglado el cierre del juego en el primer inicio en algunos teléfonos con Android 14** (por ejemplo un Moto g55): no
  podía crear sus carpetas de partidas.

## 0.1.1

- **Arreglada la pantalla negra al iniciar en teléfonos con Adreno 7xx** (por ejemplo el Adreno 730 del Snapdragon 8+ Gen
  1): su driver gráfico se rechazaba al iniciar. Tu librería de código sigue sirviendo: no hace falta armarla de nuevo.

## 0.1.0

La primera versión pública: Monster Hunter 4 Ultimate (América, 1.3.0) recompilado a código nativo para Android, con tu
propia copia del juego.

- **Nativo, no emulado:** el código del juego se recompila en tu PC a una librería para tu teléfono, y corre sobre un
  runtime propio, con los gráficos de la 3DS dibujados con Vulkan.
- **La resolución de tu teléfono** por defecto, pantalla ancha igual a tu pantalla (también las consolas 4:3, sin barras) y
  un límite de cuadros por segundo de 30 a 240, con ritmo estable opcional.
- **Modo gama baja** y **modo Tostadora** para teléfonos débiles y cacerías largas con una sola carga; se activa solo la
  primera vez en un teléfono débil.
- **Controles táctiles pensados para teléfonos:** fijar objetivo con el candado (la cámara sigue al monstruo) y el botón de objetivo para cambiar de monstruo, la barra de objetos con toques y deslizamientos sin
  cruceta, un diseño propio para arcos y ballestas, botones combinados, y un editor del diseño que también mueve el HUD del
  juego.
- **Mandos y teclados:** la palanca derecha como cámara, mapeo de botones por mando, START+SELECT para las opciones, el
  teclado completo.
- **Acciones del pueblo sin la pantalla táctil:** Tarjetas del Gremio, Gestos, Amigos y Cazadores de alquiler desde una
  lista (un botón táctil en el pueblo, SELECT en un mando); lo que abren se ve grande en el centro, con un cursor para el
  mando.
- **Menús con tu propio diseño:** los controles no cambian al abrir un menú. Una cruceta chica aparece solo mientras un
  menú la necesita (cajas de objetos, tiendas, el tablón de misiones, el menú de START…), y tus botones bajan a la mitad
  para que el menú se lea. Las dos cosas se pueden mover, cambiar de tamaño o apagar.
- **Flechas de la barra de objetos:** un toque mueve un objeto y mantenerla repite; siguen a la barra donde la pongas.
  Deslizar sigue funcionando.
- **Los toques rápidos siempre cuentan:** un toque en la pantalla táctil se sostiene hasta que el juego lo ve.
- **Créditos y licencias:** los créditos al abrir la app, un agradecimiento que aparece una sola vez, y una página con los
  créditos, el aviso legal y todas las licencias.
- **El mod de una sola pantalla** funciona (se descarga de su autor; va dentro de tu librería).
- Mods con orden de carga y conflictos, trucos en el formato de Azahar, salas de red y salas en la misma Wi-Fi, importar y
  exportar partidas, tu propio driver de GPU en Adreno, contador de FPS con la temperatura, y una pantalla de error que
  comparte el registro.
- Android 9 o superior, de 64 bits.

### Conocido

- El mapa grande de zonas del mod de una sola pantalla (aparece al tomar el Mapa de la caja de suministros) todavía no se
  puede mover.
- En el pueblo, SELECT abre las acciones del pueblo en lugar de "Personalizar paneles" del juego; para recuperarlo, pon
  "Botón de acciones del pueblo" en otro botón o apagado, en Controles.
- Con un perfil de juego de ahorro de energía, algunos teléfonos sostienen unos 105-110 FPS en lugar de 120 en el campo; a
  60 es estable.

### Descargas oficiales

MH4U para Android es gratis. Solo los links que da khorne-hub son oficiales: si la bajaste de otro lado, pagaste por ella o
vino con publicidad, no es la oficial. Compara el SHA-256 del APK con el archivo `.sha256` de la versión.
