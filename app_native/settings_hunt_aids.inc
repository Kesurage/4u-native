// Hunting aids (1.0.1, the owner's: "in the app, off by default"): the large monsters always on the game's maps, and
// the damage of each hit as a number over the monster. Graphics & Audio > Screen and HUD. The port does both from the
// game's memory, without a new code library (mh4n port/src/hunt_aids.cpp: monsters_on_map and damage_numbers in
// mh4u.ini, applied at the game's next frame); the numbers are drawn by the app over the top screen (hunt_numbers.cpp),
// never in the game's picture. Included by settings_panel.cpp.
void hunt_aids_rows(std::vector<Row>& r) {
    header(r, "hunt.header", en_es("Hunting aids", "Ayudas de caza"));  // (1.0.2: the MHGU port's section, its name)
    add_switch(r, "hunt.map", en_es("Monsters always on the map", "Monstruos siempre en el mapa"),
               &s.draft.monsters_on_map, "monsters_on_map");
    r.back().help = en_es(
        "In a quest, the large monsters show on the game's maps (the touch screen's and the top screen's) from the start, "
        "as if they were painted, with no paintball and no skill, as in the newer games. In quests you hunt alone; in "
        "a quest with other hunters (a room) the map is as the game has it. Off: as the game does it.",
        "En una misión, los monstruos grandes aparecen en los mapas del juego (el de la pantalla táctil y el de la "
        "pantalla de arriba) desde el principio, como si estuvieran pintados, sin bola de pintura ni habilidades, como "
        "en los juegos nuevos. En las misiones que cazas solo; en una misión con otros cazadores (una sala) el mapa "
        "queda como lo tiene el juego. Apagado: como lo hace el juego.");
    add_switch(r, "hunt.numbers", en_es("Damage numbers", "Números de daño"), &s.draft.damage_numbers,
               "damage_numbers");
    r.back().help = en_es(
        "Each hit on a monster, large or small, shows its damage as a number over the monster, which rises and fades in "
        "about a second. Any damage counts: yours, your Palico's, bombs, poison and the other hunters' in your room. The "
        "app draws the numbers over the top screen; the game's picture is not changed. Off: no numbers, as the game "
        "does it.",
        "Cada golpe a un monstruo, grande o chico, muestra su daño como un número sobre el monstruo, que sube y se "
        "desvanece en un segundo, más o menos. Cuenta todo el daño: el tuyo, el de tu Felyne, bombas, veneno y el de "
        "los otros cazadores de tu sala. La app dibuja los números sobre la pantalla de arriba; la imagen del juego no "
        "cambia. Apagado: sin números, como lo hace el juego.");
    // the numbers' look ([Graphics] DamageNumberSize / DamageNumberColour in mh4u-app.ini, hunt_numbers.cpp): Medium and
    // White are the look they had when they came
    static const char* const SIZE_KEYS[] = {"small", "medium", "large"};
    static const char* const COLOUR_KEYS[] = {"white", "yellow", "red", "blue", "green"};
    // (1.3.3) "wilds" is renamed mh4sd - the player's word: "forget my wilds, rename the option to mh4u system
    // damage, mh4sd for short". It never was another game's system: it reads MH4U's own damage booking and
    // classifies it by this port's own baselines. A saved "wilds" is read as mh4sd, so nobody's setting breaks.
    static const char* const STYLE_KEYS[] = {"classic", "outline", "compact", "burst", "mh4sd"};
    const bool mh4sd = s.draft.number_style == "mh4sd" || s.draft.number_style == "wilds";
    // (2.6.0) THE SIZE ROW, HIDDEN under mh4sd at the owner's word ("improve damage
    // numbers size not working because it's locked to it - remove the size option when
    // selecting the mh4u damage number"): the row's ladder (5.5/7/9 of the screen's
    // 240) is real code, but under mh4sd every number's size is the HIT'S OWN DAMAGE
    // first (the 0.9-1.9 scale, this port's reading of MH4U's booking) - the ladder's
    // 20-30 % steps vanish inside that 2x spread, and the row read as "locked". It
    // now shows only for the styles whose size IS the row's (classic, outlined,
    // compact, burst); with mh4sd the damage sizes the numbers, as on the game's own
    // sheet. A saved ini's DamageNumberSize key breaks nothing (read as medium).
    if (!mh4sd) add_choice(r, "hunt.numbers.size", en_es("Damage number size", "Tamaño de los números de daño"),
               index_of(SIZE_KEYS, 3, s.draft.number_size),
               {en_es("Small", "Chico"), en_es("Medium", "Mediano"), en_es("Large", "Grande")},
               [](int v) { s.draft.number_size = SIZE_KEYS[v];
                           // (2.4.0) THE SIZE BUG, FIXED: the row's help said "applies at
                           // once" but the draft was all it wrote - the draw reads the
                           // FILE (every 500 ms), and the file was written only at Save.
                           // The row changed nothing until Save, and a close without Save
                           // lost it: the owner's "the numbers don't change size, they
                           // are just locked". The key is written HERE now.
                           app_setting_set("Graphics", "DamageNumberSize", SIZE_KEYS[v]); },
               "DamageNumberSize", s.draft.number_size);
    r.back().help = en_es("How big the damage numbers are on the top screen. It applies at once.",
                          "Qué tan grandes se ven los números de daño en la pantalla de arriba. Se aplica al momento.");
    if (!mh4sd) {
        add_choice(r, "hunt.numbers.colour", en_es("Damage number colour", "Color de los números de daño"),
                   index_of(COLOUR_KEYS, 5, s.draft.number_colour),
                   {en_es("White", "Blanco"), en_es("Yellow", "Amarillo"), en_es("Red", "Rojo"), en_es("Light blue", "Celeste"),
                    en_es("Green", "Verde")},
                   [](int v) { s.draft.number_colour = COLOUR_KEYS[v];
                           app_setting_set("Graphics", "DamageNumberColour", COLOUR_KEYS[v]); },  // (2.4.0 live, as the help says)
                   "DamageNumberColour", s.draft.number_colour);
        r.back().help = en_es("The damage numbers' colour, always with a dark outline so they read on any ground. It applies "
                              "at once.",
                              "El color de los números de daño, siempre con un borde oscuro para que se lean sobre cualquier "
                              "fondo. Se aplica al momento.");
    }

    add_choice(r, "hunt.numbers.style", en_es("Damage number style", "Estilo de los números de daño"),
               mh4sd ? 4 : index_of(STYLE_KEYS, 5, s.draft.number_style),
               {en_es("Classic", "Clásico"), en_es("Outlined", "Con contorno"), en_es("Compact", "Compacto"),
                en_es("Burst", "Ráfaga"), "MH4U system damage (mh4sd)"},
               [](int v) { s.draft.number_style = STYLE_KEYS[v];
                            // (2.4.0) live, as the help always said: the style drives the
                            // ANIMATIONS (the pop, the marks, the wireframe look) and the
                            // draw reads the file every 500 ms. The Burst sum is a game
                            // side (mh4n) - fed the same call Save used, now.
                            app_setting_set("Graphics", "DamageNumberStyle", STYLE_KEYS[v]);
                            game_option_set("damage_number_burst", STYLE_KEYS[v] == "burst" ? "on" : "off"); },
                "DamageNumberStyle", mh4sd ? "mh4sd" : s.draft.number_style);
    r.back().help = en_es(
        "How the damage numbers look. It applies at once. Classic: as they came, rising and fading. Outlined: a thicker "
        "outline, and each number pops in. Compact: smaller and shorter. Burst: a run of hits on one monster adds up "
        "in one number that grows with each hit, with how many hits it holds. MH4U system damage (mh4sd), this port's "
        "own reading of MH4U's damage, drawn in your reference sheet's hairline wireframe: the numbers are the game's "
        "own booking of each hit (never recomputed), gold digits for a weak part, white for a hard one, amber with a "
        "shell burst for fixed damage (shells, Wyvern's Fire, bombs), grey struck through for zero, a red line drawing "
        "itself over a positive critical and a blue line with a notch under a negative one - every mark animated on "
        "the hit's own clock. The size and colour rows are hidden with it: the hit's own damage sizes each number "
        "(the 0.9-1.9 scale) and the hit's own kind colours it - the size row read as locked while it was real, so "
        "it is gone from under this style (the other styles keep it).",
        "Cómo se ven los números de daño. Se aplica al momento. Clásico: como venían, suben y se desvanecen. Con "
        "contorno: un borde más grueso, y cada número aparece con un salto. Compacto: más chicos y cortos. Ráfaga: una "
        "seguidilla de golpes a un monstruo se suma en un solo número que crece con cada golpe, con cuántos golpes "
        "lleva. Daño del sistema MH4U (mh4sd), la lectura propia de este puerto del daño de MH4U, dibujado con el trazo "
        "fino de tu hoja de referencia: los números son los que el propio juego anota de cada golpe (nunca "
        "recalculados), dígitos dorados para una parte blanda, blancos para una dura, ámbar con un estallido de "
        "cartucho para el daño fijo (cartuchos, Fuego de Wyvern, bombas), gris tachado para el cero, una línea roja "
        "que se dibuja sobre un crítico positivo y una línea azul con muesca bajo uno negativo - cada marca "
        "animada con el propio reloj del golpe. Las filas de tamaño y color se esconden con él: el daño del propio "
        "golpe da el tamaño de cada número (la escala 0.9-1.9) y el tipo de golpe lo colorea - la fila del tamaño se "
        "leía como trabada siendo real, así que se fue de bajo de este estilo (los otros estilos la conservan).");
    // the monsters' health bars (mh4u.ini monster_health_bar: mh4n's HuntAids::Healths(), drawn by hunt_bars.cpp)
    add_switch(r, "hunt.bar", en_es("Monster health bars", "Barra de vida de los monstruos"),
               &s.draft.monster_health_bar, "monster_health_bar");
    r.back().help = en_es(
        "In a quest, a thin bar at the top right of the top screen shows each large monster's name (in the game's "
        "language) and health, with its numbers; one in another area of the map is shown fainter. It only reads the game, so it works in a room too, and it hides "
        "while a menu of the game is open. Move it and size it with Customize controls and HUD. Off: as the game does it.",
        "En una misión, una barra fina arriba a la derecha de la pantalla de arriba muestra el nombre (en el idioma del "
        "juego) y la vida de cada monstruo grande, con sus números; uno que está en otra zona del mapa se ve más tenue. Solo lee el juego, así que también anda en "
        "una sala, y se esconde mientras hay un menú del juego abierto. Se mueve y se cambia de tamaño con Personalizar "
        "controles y HUD. Apagado: como lo hace el juego.");
    // the touch screen's quick items on the main screen (1.0.1.1, mh4u.ini quick_items: mh4n's GameState items_slot,
    // drawn by quick_items.cpp)
    add_switch(r, "hunt.items", en_es("Show quick items", "Mostrar objetos rápidos"), &s.draft.quick_items,
               "quick_items");
    r.back().help = en_es(
        "In a quest under way, the touch screen's quick items panel (the item shortcuts of your panel layout) also shows "
        "on the main screen, small, and a tap on an item there uses it as on the touch screen. It hides while the whole "
        "touch screen shows, with the quest menu or a large panel open, and when your layout has no quick items panel. "
        "Move it and size it with Customize controls and HUD. Off: only on the touch screen, as the game does it.",
        "En una misión en curso, el panel de objetos rápidos de la pantalla táctil (los atajos de objetos de tu "
        "distribución de paneles) también se ve en la pantalla principal, en chico, y tocar un objeto ahí lo usa como en "
        "la pantalla táctil. Se esconde mientras se ve toda la pantalla táctil, con el menú de la misión o un panel "
        "grande abierto, y si tu distribución no tiene panel de objetos rápidos. Se mueve y se cambia de tamaño con "
        "Personalizar controles y HUD. Apagado: solo en la pantalla táctil, como lo hace el juego.");
}
// (v11, D4: the suggestion "Weapon tree tweak") the weapon tree's next upgrades named instead of "?", off as it comes (the
// series hides them on purpose): weapon_tree_reveal in mh4u.ini, the port's weapon_tree_view.h Build; at once
void tree_reveal_rows(std::vector<Row>& r) {
    add_switch(r, "hunt.treereveal", en_es("Weapon tree: show what's ahead", "Árbol de armas: mostrar lo que sigue"),
               &s.draft.tree_reveal, "weapon_tree_reveal");
    r.back().help = en_es(
        "In the weapon tree (the Smithy's button), every upgrade of the line shows with its name, stats and materials, "
        "instead of only the next step as \"?\". Off: as the series does it, the upgrades you haven't reached hidden.",
        "En el árbol de armas (el botón de la Herrería), cada mejora de la línea se ve con su nombre, sus datos y sus "
        "materiales, en vez de solo el paso siguiente como \"?\". Apagado: como lo hace la saga, las mejoras a las que no "
        "llegaste, ocultas.");
}
void reset_tree_reveal() { s.draft.tree_reveal = defaults().tree_reveal; }
void reset_hunt_aids() {
    s.draft.monster_health_bar = defaults().monster_health_bar;
    s.draft.quick_items = defaults().quick_items;
    s.draft.monsters_on_map = defaults().monsters_on_map;
    s.draft.damage_numbers = defaults().damage_numbers;
    s.draft.number_size = defaults().number_size;
    s.draft.number_colour = defaults().number_colour;
    s.draft.number_style = defaults().number_style;
}
// (1.0.2: the place of the MHGU port's Hunting aids, the last section before the touch screen's)
MENU_ENTRY("graphics/screen", 95, hunt_aids_rows, reset_hunt_aids);
MENU_ENTRY("graphics/screen", 96, tree_reveal_rows, reset_tree_reveal);  // (v11: after the hunting aids, in their section)
