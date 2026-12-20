-- ============================================================================
-- Autora: Noa
-- ============================================================================
-- Contiene las estructuras de datos para las razas y clases del juego

--ES
local Races_Informations = {

[16] = {
      Name = "Eredar",
      Description = "Eredar are the ancient, fel-touched draenei who wield immense arcane and demonic power.",
};

[17] = {
      Name = "Nightborne",
      Description = "Nightborne are the children of Suramar, steeped in the Nightwell and its arcane gifts.",
};

[19] = {
      Name = "Void Elf",
      Description = "Void elves channel the shadow between the stars, wielding entropy as a weapon.",
};

[21] = {
      Name = "Lightforged Draenei",
      Description = "Lightforged draenei are infused with the Light, forged to wage the eternal war against the Legion.",
};

[22] = {
      Name = "Zandalari Troll",
      Description = "Zandalari trolls are the proud, ancient forebears of all trollkind, blessed by their loa.",
};

[23] = {
      Name = "Dark Iron Dwarf",
      Description = "Dark Iron dwarves are born of the fire beneath Blackrock, hardened and fiercely independent.",
};

[28] = {
      Name = "Dracthyr",
      Description = "Dracthyr are ancient draconic soldiers, wielding the magic of all five dragonflights.",
};

[29] = {
      Name = "Kul Tiran",
      Description = "Kul Tirans are the hardy seafarers of Boralus, steeped in the tides and old ways of Drustvar.",
};

[30] = {
      Name = "Illidari",
      Description = "Illidari are demon hunters who bound themselves to fel power to hunt the Burning Legion.",
};

[1] = {
      Name = "Humano",
      Description = "Los humanos son una raza joven y, por lo tanto, muy versátil. Dominan las artes del combate, la artesanía y la magia con una eficacia sorprendente. Su valor y optimismo los han llevado a levantar algunos de los reinos más espléndidos del mundo. En esta turbulenta era, tras generaciones de conflictos, los humanos quieren recuperar la gloria que los distinguió otrora y forjarse un nuevo y brillante futuro.",
      Spell_1 = {name = "Cada Hombre por Sí Mismo", icon = "spell_shadow_charm", description = "Elimina todos los efectos que impiden el movimiento y todos los efectos que provocan pérdida de control de tu personaje."},
      Spell_2 = {name = "Especialización con Espadas", icon = "ability_meleedamage", description = "La pericia con Espadas y Espadas de Dos Manos aumenta en 3."},
      Spell_3 = {name = "Especialización con Mazas", icon = "inv_hammer_05", description = "La pericia con Mazas y Mazas de Dos Manos aumenta en 3."},
      Spell_4 = {name = "El Espíritu Humano", icon = "inv_enchant_shardbrilliantsmall", description = "Espíritu aumentado en un 3%."},
      Spell_5 = {name = "Percepción", icon = "spell_nature_sleep", description = "Aumenta tu detección de Sigilo."},
      Spell_6 = {name = "Diplomacia", icon = "inv_misc_note_02", description = "La ganancia de reputación aumenta en un 10%."},
     },
[2] = {
      Name = "Enano",
      Description = "En el pasado, los enanos solo se preocupaban por las riquezas extraídas de las entrañas de la tierra. Fue así como hallaron vestigios de una raza divina que, según parece, les dio vida... y derecho de nacimiento encantado. Impulsados a aprender más por este descubrimiento, los enanos se consagraron a la búsqueda de artefactos perdidos y el conocimiento arcano. Hoy en día, hay arqueólogos enanos repartidos por todo el mundo.",
      Spell_1 = {name = "Especialización con Mazas", icon = "inv_hammer_05", description = "La pericia con Mazas y Mazas de Dos Manos aumenta en 5."},
      Spell_2 = {name = "Forma de Piedra", icon = "spell_shadow_unholystrength", description = "Elimina todos los efectos de veneno, enfermedad y sangrado, además aumenta tu armadura en un 10% durante 0.1 segundos."},
      Spell_3 = {name = "Especialización con Armas de Fuego", icon = "inv_musket_03", description = "Tu probabilidad de golpe crítico con Armas de Fuego aumenta en un 1%."},
      Spell_4 = {name = "Resistencia a la Escarcha", icon = "spell_frost_wizardmark", description = "Reduce la probabilidad de ser alcanzado por hechizos de Escarcha en un 2%."},
      Spell_5 = {name = "Detectar Tesoro", icon = "racial_dwarf_findtreasure", description = "Permite al enano percibir tesoros cercanos, mostrándolos en el minimapa. Dura hasta cancelación."},
     },
[3] = {
      Name = "Elfo de la Noche",
      Description = "Hace diez mil años, los elfos de la noche fundaron un vasto imperio, pero el uso imprudente de la magia primaria los llevó a la ruina. Consternados, se retiraron a los bosques donde se aislaron hasta el regreso de su antiguo enemigo: la Legión Ardiente. Entonces no tuvieron más opción que abandonar su reclusión y luchar por su lugar en el nuevo mundo.",
      Spell_1 = {name = "Fusión en las Sombras", icon = "ability_ambush", description = "Actívalo para deslizarte en las sombras, reduciendo la probabilidad de ser detectado por los enemigos. Dura hasta ser cancelado o al moverte. Al cancelarse, toda la amenaza se restaura contra enemigos aún en combate."},
      Spell_2 = {name = "Elusividad", icon = "ability_racial_ultravision", description = "Reduce la probabilidad de ser detectado mientras estás en Sigilo o en Fusión en las Sombras."},
      Spell_3 = {name = "Resistencia a la Naturaleza", icon = "spell_nature_spiritarmor", description = "Reduce la probabilidad de ser alcanzado por hechizos de Naturaleza en un 2%."},
      Spell_4 = {name = "Presteza", icon = "ability_racial_shadowmeld", description = "Reduce en un 2% la probabilidad de ser alcanzado por ataques cuerpo a cuerpo y a distancia."},
      Spell_5 = {name = "Espíritu de Fuego Fatuo", icon = "spell_nature_wispsplode", description = "Te transformas en un fuego fatuo al morir, aumentando tu velocidad en un 75%."},
     },
[4] = {
      Name = "Gnomo",
      Description = "A pesar de su baja estatura, los gnomos de Khaz Modan usaron su prodigioso intelecto para asegurarse un lugar en la Historia. Sin ninguna duda, su reino subterráneo, Gnomeregan, era una maravilla de la tecnología a vapor. Pero así y todo, perdieron la ciudad durante una invasión masiva de troggs. Ahora, los creadores de esta maravilla vagan por las tierras de los enanos, ayudándoles lo mejor que pueden.",
      Spell_1 = {name = "Artista del Escape", icon = "ability_rogue_trip", description = "Escapas de cualquier efecto que te inmovilice o reduzca tu velocidad de movimiento."},
      Spell_2 = {name = "Resistencia Arcana", icon = "spell_nature_wispsplode", description = "Reduce la probabilidad de ser alcanzado por hechizos Arcanos en un 2%."},
      Spell_3 = {name = "Mente Expansiva", icon = "inv_enchant_essenceeternallarge", description = "Intelecto aumentado en un 5%."},
      Spell_4 = {name = "Especialización en Ingeniería", icon = "inv_misc_gear_01", description = "Habilidad en Ingeniería aumentada en 15."},
     },
[5] = {
      Name = "Draenei",
      Description = "Lejos de su hogar, Argus, los honorables draenei huyeron de la Legión Ardiente durante eones antes de encontrar un planeta remoto donde asentarse. Compartieron ese mundo con los chamanísticos orcos y lo llamaron Draenor. Con el tiempo, la Legión corrompió a los orcos, quienes hicieron la guerra y casi exterminaron a los pacíficos draenei. Unos pocos afortunados escaparon y llegaron a Azeroth donde ahora buscan aliados en su batalla contra la Legión Ardiente.",
      Spell_1 = {name = "Don de los Naaru", icon = "spell_holy_holyprotection", description = "Sana al objetivo durante 15 seg. La cantidad de sanación aumenta con tu poder de ataque."},
      Spell_2 = {name = "Tallado de Gemas", icon = "spell_misc_conjuremanajewel", description = "Habilidad en Joyería aumentada en 5."},
      Spell_3 = {name = "Presencia Heroica", icon = "inv_helmet_21", description = "Aumenta la probabilidad de acierto con todos los ataques y hechizos en un 1% para ti y todos los miembros de tu grupo en un radio de 30 m."},
      Spell_4 = {name = "Resistencia a las Sombras", icon = "spell_shadow_detectinvisibility", description = "Reduce la probabilidad de ser alcanzado por hechizos de Sombras en un 2%."},
     },
[6] = {
      Name = "Orco",
      Description = "La raza de los orcos es originaria del planeta Draenor. Este pueblo pacífico, de creencias chamánicas, fue esclavizado por la Legión Ardiente y forzado a participar en la guerra contra los humanos de Azeroth. Aunque tuvieron que pasar muchos años, al final escaparon de la corrupción de los demonios y recuperaron su libertad. A día de hoy, luchan por su honor en un mundo que los odia y desprecia.",
      Spell_1 = {name = "Furia Sangrienta", icon = "racial_orc_berserkerstrength", description = "Aumenta el poder de ataque en un 6%. Dura 15 seg."},
      Spell_2 = {name = "Mando", icon = "ability_warrior_warcry", description = "El daño infligido por las mascotas aumenta en un 5%."},
      Spell_3 = {name = "Dureza", icon = "inv_helmet_23", description = "La duración de los aturdimientos se reduce un 15% adicional."},
      Spell_4 = {name = "Especialización con Hachas", icon = "inv_axe_02", description = "La pericia con Armas de Puño, Hachas y Hachas de Dos Manos aumenta en 5."},
     },
[7] = {
      Name = "No Muerto",
      Description = "Fuera del alcance del Rey Exánime, los Renegados buscan la manera de derrocarlo. El alma en pena Sylvanas lidera su sed de venganza contra la Plaga. Los humanos ahora también son el enemigo, implacables en su intento de purgar de no-muertos el mundo. A los Renegados les importan poco incluso sus aliados; para ellos, la Horda no es más que una herramienta para promover sus oscuros planes.",
      Spell_1 = {name = "Canibalismo", icon = "ability_racial_cannibalize", description = "Al activarse, regenera un 7% de la salud total cada 2 seg durante 10 seg. Solo funciona con cadáveres humanoides o no muertos a 5 m."},
      Spell_2 = {name = "Voluntad de los Renegados", icon = "spell_shadow_raisedead", description = "Elimina cualquier efecto de Encantamiento, Miedo o Sueño. Este efecto comparte un tiempo de reutilización de 45 seg con otros similares."},
      Spell_3 = {name = "Resistencia a las Sombras", icon = "spell_shadow_detectinvisibility", description = "Reduce la probabilidad de ser alcanzado por hechizos de Sombras en un 2%."},
      Spell_4 = {name = "Respiración Subacuática", icon = "spell_shadow_demonbreath", description = "La duración de la respiración bajo el agua aumenta un 233%."},
     },
[8] = {
      Name = "Tauren",
      Description = "Los tauren se esfuerzan continuamente para preservar el equilibrio de la Naturaleza y respetar los deseos de la diosa que veneran, la Madre Tierra. Hace poco fueron atacados por mortíferos centauros y habrían sido aniquilados si no hubiese sido por un encuentro fortuito con los orcos, que les ayudaron a derrotar a los intrusos. Para hacer honor a esta deuda de sangre, los tauren se unieron a la Horda, afianzando la amistad de ambas razas.",
      Spell_1 = {name = "Pisotón de Guerra", icon = "ability_warstomp", description = "Aturde hasta 5 enemigos en un radio de 8 m durante 2 seg."},
      Spell_2 = {name = "Resistencia", icon = "spell_nature_unyeildingstamina", description = "La salud base aumenta en un 5%."},
      Spell_3 = {name = "Resistencia a la Naturaleza", icon = "spell_nature_spiritarmor", description = "Reduce la probabilidad de ser alcanzado por hechizos de Naturaleza en un 2%."},
      Spell_4 = {name = "Cultivo", icon = "inv_misc_flower_01", description = "Habilidad en Herboristería aumentada en 15."},
     },
[9] = {
      Name = "Trol",
      Description = "Los fieros trols de la tribu Lanza Negra habitaban las junglas de la Vega de Tuercespina hasta que facciones guerreras los expulsaron de allí. Con el tiempo, los trols entablaron amistad con la Horda de los orcos y Thrall, el joven Jefe de Guerra orco, los convenció para que viajasen con él a Kalimdor. A pesar de su inherente herencia oscura, los trols de la tribu Lanza Negra ocupan un lugar privilegiado en la Horda.",
      Spell_1 = {name = "Rabiar", icon = "racial_troll_berserk", description = "Aumenta tu velocidad de ataque y lanzamiento en un 20% durante 10 seg."},
      Spell_2 = {name = "Regeneración", icon = "spell_nature_regenerate", description = "La tasa de regeneración de salud aumenta en un 10%. El 10% de la regeneración total continúa durante el combate."},
      Spell_3 = {name = "Asesino de Bestias", icon = "inv_misc_pelt_bear_ruin_02", description = "El daño infligido contra Bestias aumenta en un 5%."},
      Spell_4 = {name = "Especialización en Armas Arrojadizas", icon = "inv_throwingaxe_03", description = "Tu probabilidad de golpe crítico con armas arrojadizas aumenta en un 1%."},
      Spell_5 = {name = "Especialización con Arcos", icon = "inv_weapon_bow_12", description = "Tu probabilidad de golpe crítico con Arcos aumenta en un 1%."},
      Spell_6 = {name = "El Vudú Zalamero", icon = "inv_misc_idol_02", description = "Reduce la duración de todos los efectos que impiden el movimiento en un 15%. ¡Los trolls siempre se escapan, mon!"},
     },
[10] = {
      Name = "Elfo de Sangre",
      Description = "Hace mucho tiempo, los elfos nobles exiliados fundaron Quel'Thalas y allí crearon una fuente mágica, La Fuente del Sol. A pesar de que sus poderes los fortalecieron, desarrollaron una fuerte adicción a ellos.\n\nAños más tarde, la Plaga de los no-muertos destruyó La Fuente del Sol y casi la totalidad de la población de elfos nobles. Ahora, conocidos como los elfos de sangre, estos refugiados dispersos intentan reconstruir Quel'Thalas a la par que buscan una nueva fuente mágica que calme su dolorosa adicción.",
      Spell_1 = {name = "Torrente Arcano", icon = "spell_shadow_teleport", description = "Silencia a todos los enemigos en un radio de 8 m durante 2 seg y restaura un 6% de tu maná. Además, interrumpe el lanzamiento de hechizos de objetivos que no sean jugadores durante 3 seg."},
      Spell_2 = {name = "Afinidad Arcana", icon = "inv_enchant_shardglimmeringlarge", description = "Habilidad en Encantamiento aumentada en 10."},
      Spell_3 = {name = "Resistencia Mágica", icon = "spell_shadow_antimagicshell", description = "Reduce la probabilidad de ser alcanzado por hechizos en un 2%."},
     },
}

local standardRaceInfo = {
    [8] = Races_Informations[6],
    [9] = Races_Informations[7],
    [10] = Races_Informations[8],
    [11] = Races_Informations[9],
    [12] = Races_Informations[10],
}

Races_Informations[6] = {
    Name = "Worgen",
    Description = "The curse of Gilneas transformed its people into worgen, formidable beasts who now fight to reclaim their humanity.",
    Spell_1 = {name = "Aberration", icon = "spell_nature_nature_resist", description = "Reduces the chance to be hit by Nature and Shadow spells."},
    Spell_2 = {name = "Two Forms", icon = "ability_racial_twoforms", description = "Switches between human and worgen form."},
    Spell_3 = {name = "Running Wild", icon = "ability_druid_dash", description = "Drops to all fours and runs as fast as a wild animal."},
}
Races_Informations[7] = {
    Name = "High Elf",
    Description = "High elves preserve their ancient traditions and pursue balance after refusing the path taken by most of their former kin.",
    Spell_1 = {name = "Arcane Affinity", icon = "spell_holy_mindvision", description = "May restore mana, energy, runic power, or rage."},
    Spell_2 = {name = "Arcane Acuity", icon = "spell_shadow_charm", description = "Agility increased by 2%."},
    Spell_3 = {name = "Bow Specialization", icon = "inv_weapon_bow_07", description = "Increased critical chance with Bows."},
    Spell_4 = {name = "Enchanting", icon = "trade_engraving", description = "Enchanting skill increased."},
}
Races_Informations[8] = standardRaceInfo[8]
Races_Informations[9] = standardRaceInfo[9]
Races_Informations[10] = standardRaceInfo[10]
Races_Informations[11] = standardRaceInfo[11]
Races_Informations[12] = {
    Name = "Goblin",
    Description = "Clever and resourceful, goblins turn invention, commerce, and explosives into weapons of survival.",
    Spell_1 = {name = "Best Deals Anywhere", icon = "inv_misc_coin_08", description = "Always receives the best possible gold discount."},
    Spell_2 = {name = "Rocket Barrage", icon = "ability_hunter_misdirection", description = "Launches belt rockets at an enemy, dealing fire damage."},
    Spell_3 = {name = "Rocket Jump", icon = "ability_rogue_bladetwisting", description = "Activates the rocket belt to jump forward."},
    Spell_4 = {name = "Time is Money", icon = "ability_rogue_sprint", description = "Attack and casting speed increased by 1%."},
}
Races_Informations[13] = standardRaceInfo[12]
Races_Informations[14] = {
    Name = "Mag'har Orc",
    Description = "The uncorrupted orc clans of Draenor fight with pride, courage, and an unrelenting sense of honor.",
    Spell_1 = {name = "Ancestral Call", icon = "spell_nature_ancestralguardian", description = "Calls on your uncorrupted ancestors to increase attack power and spell damage."},
    Spell_2 = {name = "Savage Blood", icon = "racial_orc_command", description = "Grants a chance to resist Curse, Disease, and Poison effects."},
    Spell_3 = {name = "Sympathetic Vigor", icon = "ability_hunter_beastcall", description = "Increases your pet's maximum health."},
    Spell_4 = {name = "Unwavering Will", icon = "inv_helmet_23", description = "Reduces the duration of Stun effects."},
}
Races_Informations[15] = {
    Name = "Sethrak",
    Description = "Cunning champions of the sands, the Sethrak wield elemental magic and ancient secrets against their enemies.",
    Spell_1 = {name = "Sandswept", icon = "spell_nature_earthquake", description = "Resistant to Nature damage."},
    Spell_2 = {name = "Desert Mastery", icon = "spell_shadow_shadowfiend", description = "Increased mastery of desert survival."},
}

local goblinInfo = Races_Informations[12]
local bloodElfInfo = Races_Informations[13]
local eredarInfo = Races_Informations[16]
local nightborneInfo = Races_Informations[17]
local magharInfo = Races_Informations[14]
local sethrakInfo = Races_Informations[15]
local brokenInfo = {
    Name = "Broken",
    Description = "Broken draenei survive through ingenuity, stealth, and an unbroken connection to the Naaru.",
    Spell_1 = {name = "Salvager", icon = "trade_engineering", description = "Engineering and Mining skill increased by 10, and repair costs reduced by 10%."},
    Spell_2 = {name = "Krokul Cunning", icon = "ability_hunter_misdirection", description = "Reduces the radius at which enemies detect you by 5 yards."},
    Spell_3 = {name = "Fel-Scarred", icon = "spell_shadow_antimagicshell", description = "Magic effects that would drain your mana are 10% less effective, and Shadow resistance increased by 10."},
    Spell_4 = {name = "Echo of the Naaru", icon = "spell_holy_holyprotection", description = "Restore 15% maximum health over 10 seconds. 3 minute cooldown."},
}
Races_Informations[8] = sethrakInfo
Races_Informations[9] = standardRaceInfo[8]
Races_Informations[10] = standardRaceInfo[9]
Races_Informations[11] = standardRaceInfo[10]
Races_Informations[12] = standardRaceInfo[11]
Races_Informations[13] = goblinInfo
Races_Informations[14] = bloodElfInfo
Races_Informations[15] = magharInfo
Races_Informations[14] = brokenInfo
Races_Informations[16] = { Name = "Pandaren", Description = "Disciplined and resilient people of the mists." }
Races_Informations[17] = { Name = "Vulpera", Description = "Resourceful desert survivors and clever allies." }
Races_Informations[18] = { Name = "Darkfallen", Description = "Children of the night, bound by shadow and blood." }
Races_Informations[19] = { Name = "Void Elf", Description = _G.RACE_INFO_VOIDELF or "Shadow-touched elves who wield the Void from Telogrus Rift." }

local raceInfoByFileString = {
    HUMAN = Races_Informations[1],
    DWARF = Races_Informations[2],
    NIGHTELF = Races_Informations[3],
    GNOME = Races_Informations[4],
    DRAENEI = Races_Informations[5],
    WORGEN = Races_Informations[6],
    HIGHELF = Races_Informations[7],
    SETHRAK = Races_Informations[8],
    ORC = Races_Informations[9],
    SCOURGE = Races_Informations[10],
    TAUREN = Races_Informations[11],
    TROLL = Races_Informations[12],
    GOBLIN = Races_Informations[13],
    BROKEN = Races_Informations[14],
    MAGHAR = Races_Informations[15],
    PANDAREN = Races_Informations[16],
    VULPERA = Races_Informations[17],
    DARKFALLEN = Races_Informations[18],
    DARKFALLENHORDE = Races_Informations[18],
    BLOODELF = bloodElfInfo,
    SKYBORNE = bloodElfInfo,
    SKYBORNEHORDE = bloodElfInfo,
    EREDAR = eredarInfo,
    NIGHTBORNE = nightborneInfo,
    VOIDELF = Races_Informations[19],
    LIGHTFORGEDDRAENEI = Races_Informations[21],
    ZANDALARITROLL = Races_Informations[22],
    DARKIRONDWARF = Races_Informations[23],
    DRACTHYR = Races_Informations[28],
    KULTIRAN = Races_Informations[29],
    ILLIDARI = Races_Informations[30],
}

local Class_Informations = {
[1] = {
      Name = "Guerrero",
      Description = "Los guerreros son los maestros del combate cuerpo a cuerpo, capaces de usar una gran variedad de armas y armaduras. Su fuerza y resistencia los convierten en tanques formidables, capaces de proteger a sus aliados mientras infligen daño devastador a sus enemigos.",
      Roles = "Daño cuerpo a cuerpo, Tanque.",
     },
[2] = {
      Name = "Paladín",
      Description = "Los paladines son guerreros sagrados que combinan el combate cuerpo a cuerpo con la magia divina. Dedicados a la justicia y la protección de los inocentes, pueden sanar aliados, protegerlos con bendiciones y castigar a los malvados con poder sagrado.",
      Roles = "Daño cuerpo a cuerpo, Tanque, Sanador.",
     },
[3] = {
      Name = "Cazador",
      Description = "Los cazadores son maestros del combate a distancia y la supervivencia en la naturaleza. Acompañados por sus fieles compañeros animales, pueden rastrear enemigos, tender trampas y atacar desde la distancia con arcos y armas de fuego.",
      Roles = "Daño a distancia.",
     },
[4] = {
      Name = "Pícaro",
      Description = "Los pícaros son maestros del sigilo y el engaño, capaces de moverse sin ser detectados y atacar desde las sombras. Su agilidad y destreza les permiten infligir daño crítico letal, mientras evitan los ataques enemigos con movimientos ágiles.",
      Roles = "Daño cuerpo a cuerpo.",
     },
[5] = {
      Name = "Sacerdote",
      Description = "Los sacerdotes son maestros de la magia divina, dedicados a sanar y proteger a sus aliados. Aunque también pueden canalizar poderes sombríos, su verdadera fuerza radica en su capacidad para restaurar la vida y brindar protección espiritual.",
      Roles = "Daño a distancia, Sanador.",
     },
[6] = {
      Name = "Caballero de la Muerte",
      Description = "Los caballeros de la muerte son guerreros no muertos que han dominado las artes necrománticas. Una vez sirvientes del Rey Exánime, ahora luchan con su propia voluntad, combinando habilidades marciales con magia sombría y poderes sobre la muerte.",
      Roles = "Daño cuerpo a cuerpo, Tanque.",
      },
[7] = {
      Name = "Chamán",
      Description = "Los chamanes son intermediarios entre el mundo espiritual y el físico, capaces de canalizar los elementos y comunicarse con los espíritus. Pueden sanar a sus aliados, invocar tótems poderosos y desatar la furia de los elementos sobre sus enemigos.",
      Roles = "Daño cuerpo a cuerpo, Daño a distancia, Sanador.",
      },
[8] = {
      Name = "Mago",
      Description = "Los magos son maestros de las artes arcanas, capaces de canalizar poderosos hechizos elementales. Aunque frágiles físicamente, su dominio de la magia los convierte en una fuerza devastadora en el campo de batalla, capaces de controlar el hielo, el fuego y las fuerzas arcanas.",
      Roles = "Daño a distancia.",
      },
[9] = {
      Name = "Brujo",
      Description = "Los brujos han hecho pactos con fuerzas demoníacas para obtener poder. Maestros de la magia sombría y vil, pueden invocar demonios, drenar la vida de sus enemigos y canalizar energías corruptoras para devastar el campo de batalla.",
      Roles = "Daño a distancia.",
      },
[10] = {
      Name = "Druida",
      Description = "Los druidas son guardianes de la naturaleza, capaces de transformarse en diferentes formas animales. Su versatilidad les permite cumplir múltiples roles: pueden sanar como sacerdotes, tanquear como guerreros, o infligir daño como magos, todo mientras mantienen su conexión con el mundo natural.",
      Roles = "Daño cuerpo a cuerpo, Daño a distancia, Tanque, Sanador.",
      },
};

local RaceTooltipPositions = {
    Alliance = {
        [1] = { -- Humano
            high = {point = "TOPLEFT", relPoint = "TOPRIGHT", x = 20, y = 20},
            low = {point = "BOTTOMLEFT", relPoint = "TOPRIGHT", x = 20, y = -80},
            veryLow = {point = "BOTTOMLEFT", relPoint = "TOPRIGHT", x = 20, y = -180},
            default = {point = "LEFT", relPoint = "RIGHT", x = 20, y = 0}
        },
        [2] = { -- Enano
            high = {point = "TOPLEFT", relPoint = "TOPRIGHT", x = 20, y = 40},
            low = {point = "BOTTOMLEFT", relPoint = "TOPRIGHT", x = 20, y = -60},
            veryLow = {point = "BOTTOMLEFT", relPoint = "TOPRIGHT", x = 20, y = -140},
            default = {point = "LEFT", relPoint = "RIGHT", x = 20, y = 20}
        },
        [3] = { -- Elfo de la noche
            high = {point = "TOPLEFT", relPoint = "TOPRIGHT", x = 20, y = 20},
            low = {point = "BOTTOMLEFT", relPoint = "TOPRIGHT", x = 20, y = -80},
            veryLow = {point = "BOTTOMLEFT", relPoint = "TOPRIGHT", x = 20, y = -180},
            default = {point = "LEFT", relPoint = "RIGHT", x = 20, y = 0}
        },
        [4] = { -- Gnomo
            high = {point = "TOPLEFT", relPoint = "TOPRIGHT", x = 20, y = 40},
            low = {point = "BOTTOMLEFT", relPoint = "TOPRIGHT", x = 20, y = -60},
            veryLow = {point = "BOTTOMLEFT", relPoint = "TOPRIGHT", x = 20, y = -140},
            default = {point = "LEFT", relPoint = "RIGHT", x = 20, y = 20}
        },
        [5] = { -- Draenei
            high = {point = "TOPLEFT", relPoint = "TOPRIGHT", x = 20, y = 20},
            low = {point = "BOTTOMLEFT", relPoint = "TOPRIGHT", x = 20, y = -80},
            veryLow = {point = "BOTTOMLEFT", relPoint = "TOPRIGHT", x = 20, y = -180},
            default = {point = "LEFT", relPoint = "RIGHT", x = 20, y = 0}
        }
    },
    Horde = {
        [6] = { -- Orco
            high = {point = "TOPRIGHT", relPoint = "TOPLEFT", x = -20, y = 20},
            veryLow = {point = "BOTTOMRIGHT", relPoint = "TOPLEFT", x = -20, y = -120},
            default = {point = "RIGHT", relPoint = "LEFT", x = -20, y = 0}
        },
        [7] = { -- No-muerto
            high = {point = "TOPRIGHT", relPoint = "TOPLEFT", x = -20, y = 40},
            veryLow = {point = "BOTTOMRIGHT", relPoint = "TOPLEFT", x = -20, y = -80},
            default = {point = "RIGHT", relPoint = "LEFT", x = -20, y = 20}
        },
        [8] = { -- Tauren
            high = {point = "TOPRIGHT", relPoint = "TOPLEFT", x = -20, y = 20},
            veryLow = {point = "BOTTOMRIGHT", relPoint = "TOPLEFT", x = -20, y = -120},
            default = {point = "RIGHT", relPoint = "LEFT", x = -20, y = 0}
        },
        [9] = { -- Trol
            high = {point = "TOPRIGHT", relPoint = "TOPLEFT", x = -20, y = 40},
            veryLow = {point = "BOTTOMRIGHT", relPoint = "TOPLEFT", x = -20, y = -80},
            default = {point = "RIGHT", relPoint = "LEFT", x = -20, y = 20}
        },
        [10] = { -- Elfo de sangre
            high = {point = "TOPRIGHT", relPoint = "TOPLEFT", x = -20, y = 20},
            veryLow = {point = "BOTTOMRIGHT", relPoint = "TOPLEFT", x = -20, y = -120},
            default = {point = "RIGHT", relPoint = "LEFT", x = -20, y = 0}
        }
    }
}

function GetRaceTooltipPosition(raceID, button)
    local screenHeight = GetScreenHeight()
    local buttonTop = button:GetTop()
    local buttonBottom = button:GetBottom()

    local faction = GetFactionForRaceID(raceID)
    local positions = RaceTooltipPositions[faction][raceID]

    if not positions then
        return {point = "CENTER", relPoint = "CENTER", x = 0, y = 0}
    end

    if buttonTop > screenHeight * 0.66 then
        return positions.high
    elseif buttonBottom < screenHeight * 0.44 and positions.low then
        return positions.low
    elseif buttonBottom < screenHeight * 0.33 and positions.veryLow then
        return positions.veryLow
    else
        return positions.default
    end
end

local RACE_DATA = {
    [1]  = { glueString = "HUMAN",     faction = "Alliance" },
    [2]  = { glueString = "DWARF",     faction = "Alliance" },
    [3]  = { glueString = "NIGHT_ELF", faction = "Alliance" },
    [4]  = { glueString = "GNOME",     faction = "Alliance" },
    [5]  = { glueString = "DRAENEI",   faction = "Alliance" },
    [6]  = { glueString = "WORGEN",    faction = "Alliance" },
    [7]  = { glueString = "HIGHELF",   faction = "Alliance" },
    [8]  = { glueString = "SETHRAK",   faction = "Horde" },
    [9]  = { glueString = "ORC",       faction = "Horde" },
    [10] = { glueString = "SCOURGE",   faction = "Horde" },
    [11] = { glueString = "TAUREN",    faction = "Horde" },
    [12] = { glueString = "TROLL",     faction = "Horde" },
    [13] = { glueString = "GOBLIN",    faction = "Horde" },
    [14] = { glueString = "BROKEN",   faction = "Horde" },
    [15] = { glueString = "MAGHAR",    faction = "Horde" },
    [16] = { glueString = "PANDAREN", faction = "Alliance" },
    [17] = { glueString = "VULPERA",  faction = "Horde" },
    [18] = { glueString = "DARKFALLEN", faction = "Alliance" },
    [19] = { glueString = "DARKFALLEN", faction = "Horde" },
}

local EXACT_RACE_DATA = {
    [78]={glueString="ETHEREALHORDE",name="Ethereal",faction="Horde",fileString="EtherealHorde"},
    [77]={glueString="ETHEREALALLIANCE",name="Ethereal",faction="Alliance",fileString="EtherealAlliance"},
    [76] = {glueString="VENTHYRHORDE", name="Venthyr", faction="Horde", fileString="VenthyrHorde"},
    [75] = {glueString="KYRIANALLIANCE", name="Kyrian", faction="Alliance", fileString="KyrianAlliance"},
    [74] = {glueString="CENTAURHORDE", name="Centaur", faction="Horde", fileString="CentaurHorde"},
    [73] = {glueString="CENTAURALLIANCE", name="Centaur", faction="Alliance", fileString="CentaurAlliance"},
    [72] = {glueString="SLIMEGIANTHORDE", name="Slime Giant", faction="Horde", fileString="SlimeGiantHorde"},
    [71] = {glueString="SLIMEGIANTALLIANCE", name="Slime Giant", faction="Alliance", fileString="SlimeGiantAlliance"},
    [70] = {glueString="DRAKONIDHORDE", name="Drakonid", faction="Horde", fileString="DrakonidHorde"},
    [69] = {glueString="DRAKONIDALLIANCE", name="Drakonid", faction="Alliance", fileString="DrakonidAlliance"},
    [68] = {glueString="ARAKKOAHORDE", name="Arakkoa", faction="Horde", fileString="ArakkoaHorde"},
    [67] = {glueString="DRAKKINHORDE", name="Drakkin", faction="Horde", fileString="DrakkinHorde"},
    [66] = {glueString="DRAKKINALLIANCE", name="Drakkin", faction="Alliance", fileString="DrakkinAlliance"},
    [65] = {glueString="JINYUALLIANCE", name="Jinyu", faction="Alliance", fileString="JinyuAlliance"},
    [64] = {glueString="SABERONHORDE", name="Saberon", faction="Horde", fileString="SaberonHorde"},
    [61] = {glueString="OGREALLIANCE", name="Ogre", faction="Alliance", fileString="OgreAlliance"},
    [60] = { glueString="OGREHORDE", name="Ogre", faction="Horde", fileString="OgreHorde" },
    [63] = {glueString="GNOLLHORDE", name="Gnoll", faction="Horde", fileString="GnollHorde"},
    [62] = { glueString="SETHRAKALLIANCE", name="Sethrak", faction="Alliance", fileString="SethrakAlliance" },
    [54] = { glueString="NAGAHORDE", name="Naga", faction="Horde", fileString="NagaHorde" },
    [55] = { glueString="TUSKARR", name="Tuskarr", faction="Alliance", fileString="Tuskarr" },
    [56] = { glueString="VRYKUL", name="Vrykul", faction="Alliance", fileString="Vrykul" },
    [57] = { glueString="VRYKULHORDE", name="Vrykul", faction="Horde", fileString="VrykulHorde" },
    [58] = { glueString="THINHUMAN", name="Forgotten", faction="Alliance", fileString="ThinHuman" },
    [59] = { glueString="THINHUMANHORDE", name="Forgotten", faction="Horde", fileString="ThinHumanHorde" },
    [20] = { glueString="VULPERA", name="Vulpera", faction="Horde", fileString="Vulpera" },
    [50] = { glueString="HARANIR", name="Haranir", faction="Alliance", fileString="Haranir" },
    [51] = { glueString="HARANIRHORDE", name="Haranir", faction="Horde", fileString="HaranirHorde" },
    [48] = { glueString="EARTHEN", name="Earthen", faction="Alliance", fileString="Earthen" },
    [49] = { glueString="EARTHENHORDE", name="Earthen", faction="Horde", fileString="EarthenHorde" },
    [46] = { glueString = "HIGHMOUNTAINTAUREN", name = "Highmountain Tauren", faction = "Horde", fileString = "HighmountainTauren" },
    [47] = { glueString = "MECHAGNOME", name = "Mechagnome", faction = "Alliance", fileString = "Mechagnome" },
    [52] = { glueString = "SKYBORNE", name = "High Order Skyborne", faction = "Alliance", fileString = "Skyborne" },
    [53] = { glueString = "SKYBORNEHORDE", name = "Windshaper Skyborne", faction = "Horde", fileString = "SkyborneHorde" },
    [45] = { glueString = "MAGHAR", name = "Mag'har Orc", faction = "Horde", fileString = "Maghar" },
}

local EXACT_RACE_ID_BY_FILE_STRING = {}
for exactRaceID, exactRaceData in pairs(EXACT_RACE_DATA) do
    if exactRaceData.fileString then
        EXACT_RACE_ID_BY_FILE_STRING[strupper(exactRaceData.fileString)] = exactRaceID
    end
end

local function GetExactRaceIDForFileString(fileString)
    if not fileString then
        return nil
    end
    return EXACT_RACE_ID_BY_FILE_STRING[strupper(fileString)]
end

local ALLIANCE_RACES = {1, 2, 3, 4, 5, 6, 7, 16, 18}
local HORDE_RACES = {8, 9, 10, 11, 12, 13, 14, 15, 17, 19}

local function GetRaceName(raceID)
    local exactRaceData = EXACT_RACE_DATA[raceID]
    if exactRaceData then
        return exactRaceData.name
    end

    local raceData = RACE_DATA[raceID]
    if not raceData then
        return "Human"
    end

    return _G[raceData.glueString] or raceData.glueString
end

local function GetFactionForRaceID(raceID)
    local exactRaceData = EXACT_RACE_DATA[raceID]
    if exactRaceData then
        return exactRaceData.faction
    end

    local _, faction = GetFactionForRace(raceID)
    if faction then
        return faction
    end
    local raceData = RACE_DATA[raceID]
    return raceData and raceData.faction or "Alliance"
end

local function GetRaceNamesByFaction(faction)
    local names = {}
    local raceList = (faction == "Alliance") and ALLIANCE_RACES or HORDE_RACES

    for _, raceID in ipairs(raceList) do
        table.insert(names, GetRaceName(raceID))
    end

    return names
end

local AllianceRaces = GetRaceNamesByFaction("Alliance")
local HordeRaces = GetRaceNamesByFaction("Horde")

local function GetCurrentRaceName()
    local raceID = GetSelectedRace()
    return GetRaceName(raceID)
end

local function GetRacesByFaction(allowedRaces)
    local allianceList = {}
    local hordeList = {}

    for _, race in ipairs(allowedRaces) do
        local isAlliance = false
        for _, allianceRace in ipairs(AllianceRaces) do
            if race == allianceRace then
                table.insert(allianceList, race)
                isAlliance = true
                break
            end
        end

        if not isAlliance then
            for _, hordeRace in ipairs(HordeRaces) do
                if race == hordeRace then
                    table.insert(hordeList, race)
                    break
                end
            end
        end
    end

    return allianceList, hordeList
end

local RACE_NAME_CACHE = {}

local function GetFactionForRaceName(raceName)
    if not raceName then return "Horde" end

    if RACE_NAME_CACHE[raceName] then
        return RACE_NAME_CACHE[raceName]
    end

    for _, raceData in pairs(EXACT_RACE_DATA) do
        if raceData.name == raceName then
            RACE_NAME_CACHE[raceName] = raceData.faction
            return raceData.faction
        end
    end

    local currentLocale = GetLocale()
    local faction = nil

    for _, raceData in pairs(RACE_DATA) do
        local baseKey = raceData.glueString

        for _, genderKey in ipairs({"_MALE", "_FEMALE"}) do
            local fullKey = baseKey .. genderKey
            local localizedName = _G[fullKey]

            if localizedName and localizedName == raceName then
                faction = raceData.faction
                break
            end
        end

        if faction then
            break
        end
    end

    if not faction then
        faction = "Horde"
    end

    RACE_NAME_CACHE[raceName] = faction
    return faction
end

_G.RACE_1 = "Humano"
_G.RACE_2 = "Enano"
_G.RACE_3 = "Elfo de la noche"
_G.RACE_4 = "Gnomo"
_G.RACE_5 = "Draenei"
_G.RACE_6 = "Worgen"
_G.RACE_7 = "High Elf"
_G.RACE_8 = "Sethrak"
_G.RACE_9 = "Orc"
_G.RACE_10 = "Undead"
_G.RACE_11 = "Tauren"
_G.RACE_12 = "Troll"
_G.RACE_13 = "Goblin"
_G.RACE_14 = "Broken"
_G.RACE_15 = "Mag'har Orc"
_G.RACE_18 = "Darkfallen"
_G.RACE_19 = "Darkfallen"
_G.WORGEN = "Worgen"
_G.HIGHELF = "High Elf"
_G.GOBLIN = "Goblin"
_G.MAGHAR = "Mag'har Orc"
_G.SETHRAK = "Sethrak"
_G.WORGEN_MALE = "Worgen"
_G.WORGEN_FEMALE = "Worgen"
_G.HIGHELF_MALE = "High Elf"
_G.HIGHELF_FEMALE = "High Elf"
_G.GOBLIN_MALE = "Goblin"
_G.GOBLIN_FEMALE = "Goblin"
_G.MAGHAR_MALE = "Mag'har Orc"
_G.MAGHAR_FEMALE = "Mag'har Orc"
_G.SETHRAK_MALE = "Sethrak"
_G.SETHRAK_FEMALE = "Sethrak"
_G.BROKEN = "Broken"
_G.BROKEN_MALE = "Broken"
_G.BROKEN_FEMALE = "Broken"
_G.DARKFALLEN = "Darkfallen"
_G.DARKFALLEN_MALE = "Darkfallen"
_G.DARKFALLEN_FEMALE = "Darkfallen"

local function GetGlueText(key, fallback)
    return _G[key] or fallback
end

local raceLocalization = {
    [1] = {token = "HUMAN", name = "Human", spells = {"Every Man for Himself", "Sword Specialization", "Mace Specialization", "The Human Spirit", "Perception", "Diplomacy"}},
    [2] = {token = "DWARF", name = "Dwarf", spells = {"Mace Specialization", "Stoneform", "Gun Specialization", "Frost Resistance", "Find Treasure"}},
    [3] = {token = "NIGHTELF", name = "Night Elf", spells = {"Shadowmeld", "Elusiveness", "Nature Resistance", "Quickness", "Wisp Spirit"}},
    [4] = {token = "GNOME", name = "Gnome", spells = {"Escape Artist", "Arcane Resistance", "Expansive Mind", "Engineering Specialization"}},
    [5] = {token = "DRAENEI", name = "Draenei", spells = {"Gift of the Naaru", "Gemcutting", "Heroic Presence", "Shadow Resistance"}},
    [6] = {token = "WORGEN", name = "Worgen", spells = {"Aberration", "Two Forms", "Running Wild"}},
    [7] = {token = "HIGHELF", name = "High Elf", spells = {"Arcane Affinity", "Arcane Acuity", "Bow Specialization", "Enchanting"}},
    [8] = {token = "SETHRAK", name = "Sethrak", spells = {"Sandswept", "Desert Mastery"}},
    [9] = {token = "ORC", name = "Orc", spells = {"Blood Fury", "Command", "Hardiness", "Axe Specialization"}},
    [10] = {token = "SCOURGE", name = "Undead", spells = {"Cannibalize", "Will of the Forsaken", "Shadow Resistance", "Underwater Breathing"}},
    [11] = {token = "TAUREN", name = "Tauren", spells = {"War Stomp", "Endurance", "Nature Resistance", "Cultivation"}},
    [12] = {token = "TROLL", name = "Troll", spells = {"Berserking", "Regeneration", "Beast Slaying", "Throwing Weapon Specialization", "Bow Specialization", "Da Voodoo Shuffle"}},
    [13] = {token = "GOBLIN", name = "Goblin", spells = {"Best Deals Anywhere", "Alchemy", "Gobber", "Rocket Barrage", "Rocket Jump", "Time is Money"}},
    [14] = {token = "BROKEN", name = "Broken", spells = {"Salvager", "Krokul Cunning", "Fel-Scarred", "Echo of the Naaru"}},
    [15] = {token = "MAGHAR", name = "Mag'har Orc", spells = {"Ancestral Call", "Savage Blood", "Sympathetic Vigor", "Unwavering Will"}},
    [16] = {token = "PANDAREN", name = "Pandaren", spells = {}},
    [17] = {token = "VULPERA", name = "Vulpera", spells = {}},
    [18] = {token = "DARKFALLEN", name = "Darkfallen", spells = {"Crimson Thirst", "Shadow Resistance", "Vampiric Sustenance", "Children of the Night"}},
}

for raceID, data in pairs(raceLocalization) do
    local info = Races_Informations[raceID]
    if info then
        info.Name = data.name
        info.Description = GetGlueText("RACE_INFO_" .. data.token, info.Description)
        for spellIndex, spellName in ipairs(data.spells) do
            local spell = info["Spell_" .. spellIndex]
            if spell then
                spell.name = spellName
                spell.description = GetGlueText("ABILITY_INFO_" .. data.token .. spellIndex, spell.description)
            end
        end
    end
    _G["RACE_" .. raceID] = data.name
end

bloodElfInfo.Name = "Blood Elf"
bloodElfInfo.Description = GetGlueText(
    "RACE_INFO_BLOODELF",
    "Long ago the exiled high elves founded Quel'Thalas, where they created a magical fount called the Sunwell. Though they were strengthened by its powers, they also grew increasingly dependent on them.|n|n" ..
    "Ages later the undead Scourge destroyed the Sunwell and most of the high elf population. Now called blood elves, these scattered refugees are rebuilding Quel'Thalas as they search for a new magic source to satisfy their painful addiction."
)

local classLocalization = {
    [1] = {Name = "Warrior", Description = "Masters of armed combat who use strength and armor to protect allies and defeat enemies.", Roles = "Melee Damage, Tank."},
    [2] = {Name = "Paladin", Description = "Holy warriors who combine martial skill with divine magic to protect and heal their allies.", Roles = "Melee Damage, Tank, Healer."},
    [3] = {Name = "Hunter", Description = "Ranged fighters who track enemies, set traps, and fight alongside loyal animal companions.", Roles = "Ranged Damage."},
    [4] = {Name = "Rogue", Description = "Masters of stealth and deception who strike from the shadows with speed and precision.", Roles = "Melee Damage."},
    [5] = {Name = "Priest", Description = "Wielders of divine and shadow magic who restore health, protect allies, and punish enemies.", Roles = "Ranged Damage, Healer."},
    [6] = {Name = "Death Knight", Description = "Undead warriors who combine martial skill with necromantic and shadow magic.", Roles = "Melee Damage, Tank."},
    [7] = {Name = "Shaman", Description = "Elemental spellcasters who call on spirits and totems to heal allies or destroy enemies.", Roles = "Melee Damage, Ranged Damage, Healer."},
    [8] = {Name = "Mage", Description = "Fragile but powerful spellcasters who command fire, frost, and arcane magic.", Roles = "Ranged Damage."},
    [9] = {Name = "Warlock", Description = "Dark spellcasters who drain life, corrupt enemies, and summon demonic servants.", Roles = "Ranged Damage."},
    [10] = {Name = "Druid", Description = "Versatile guardians of nature who shift forms to heal, tank, or deal damage.", Roles = "Melee Damage, Ranged Damage, Tank, Healer."},
}

for classID, data in pairs(classLocalization) do
    Class_Informations[classID] = data
end

_G.Races_Informations = Races_Informations
_G.RaceInfoByFileString = raceInfoByFileString
_G.Class_Informations = Class_Informations
_G.ClassRaces = ClassRaces or {}
_G.GetRaceTooltipPosition = GetRaceTooltipPosition

_G.GetRaceName = GetRaceName
_G.GetFactionForRaceID = GetFactionForRaceID
_G.GetRaceNamesByFaction = GetRaceNamesByFaction
_G.GetCurrentRaceName = GetCurrentRaceName
_G.GetRacesByFaction = GetRacesByFaction

_G.ALLIANCE_RACES = ALLIANCE_RACES
_G.HORDE_RACES = HORDE_RACES
_G.RACE_DATA = RACE_DATA
_G.EXACT_RACE_DATA = EXACT_RACE_DATA
_G.GetExactRaceIDForFileString = GetExactRaceIDForFileString
_G.AllianceRaces = AllianceRaces
_G.HordeRaces = HordeRaces

_G.GetFactionForRaceName = GetFactionForRaceName

-- Retroported race presentation: preserve the installed racial abilities and use distinct lore/name tables.
local skybornDescriptions = {
    SKYBORNE = "Azure-skinned elves distinguished by their feathered hair and keen magical senses. "
        .. "The High Order stand with the Alliance.",
    SKYBORNEHORDE = "Azure-skinned elves distinguished by their feathered hair and keen magical senses. "
        .. "The Windshapers stand with the Horde.",
};
for token,description in pairs(skybornDescriptions) do
    local source = RaceInfoByFileString[token];
    local info = {};
    for key,value in pairs(source or {}) do info[key] = value; end
    info.Name = token == "SKYBORNE" and "High Order Skyborn" or "Windshaper Skyborn";
    info.Description = description;
    RaceInfoByFileString[token] = info;
    _G["RACE_INFO_"..token] = description;
    _G["RACE_INFO_"..token.."_FEMALE"] = description;
end

RaceInfoByFileString.MECHAGNOME = {Name="Mechagnome", Description="The clever mechagnomes balance flesh with technology, making them innovative allies of the Alliance.", RacialTraits={}};

local highmountainInfo = {};
for key,value in pairs(RaceInfoByFileString.TAUREN or {}) do highmountainInfo[key]=value; end
highmountainInfo.Name="Highmountain Tauren";
highmountainInfo.Description="Descendants of Huln Highmountain, these tauren honor the spirits of earth, river, and sky. United beneath their ancestral antlers, the tribes of Highmountain stand with their kin in the Horde.";
RaceInfoByFileString.HIGHMOUNTAINTAUREN=highmountainInfo;

local earthenInfo = {};
for key,value in pairs(RaceInfoByFileString.DWARF or {}) do earthenInfo[key]=value; end
earthenInfo.Name="Earthen"; earthenInfo.Description="Forged by the titans from living stone, the earthen have broken free of their ancient edicts. They venture beyond Khaz Algar with curiosity and resolve, choosing their own paths in Azeroth.";
RaceInfoByFileString.EARTHEN=earthenInfo;

local earthenInfo = {};
for key,value in pairs(RaceInfoByFileString.ORC or {}) do earthenInfo[key]=value; end
earthenInfo.Name="Earthen"; earthenInfo.Description="Forged by the titans from living stone, the earthen have broken free of their ancient edicts. They venture beyond Khaz Algar with curiosity and resolve, choosing their own paths in Azeroth.";
RaceInfoByFileString.EARTHENHORDE=earthenInfo;

local haranirInfo = {};
for key,value in pairs(RaceInfoByFileString.NIGHTELF or {}) do haranirInfo[key]=value; end
haranirInfo.Name="Haranir"; haranirInfo.Description="Ferocious, watchful guardians, the haranir keep an ever-present vigil over the wild domains of their long-absent Goddess, in hopes that she might one day return.";
RaceInfoByFileString.HARANIR=haranirInfo;

local haranirInfo = {};
for key,value in pairs(RaceInfoByFileString.TROLL or {}) do haranirInfo[key]=value; end
haranirInfo.Name="Haranir"; haranirInfo.Description="Ferocious, watchful guardians, the haranir keep an ever-present vigil over the wild domains of their long-absent Goddess, in hopes that she might one day return.";
RaceInfoByFileString.HARANIRHORDE=haranirInfo;

do local info = {};
for key,value in pairs(RaceInfoByFileString.ORC or {}) do info[key]=value; end
info.Name="Naga";
RaceInfoByFileString.NAGAHORDE=info; end

do local info = {};
for key,value in pairs(RaceInfoByFileString.DWARF or {}) do info[key]=value; end
info.Name="Tuskarr";
RaceInfoByFileString.TUSKARR=info; end

do local info = {};
for key,value in pairs(RaceInfoByFileString.HUMAN or {}) do info[key]=value; end
info.Name="Vrykul";
RaceInfoByFileString.VRYKUL=info; end

do local info = {};
for key,value in pairs(RaceInfoByFileString.ORC or {}) do info[key]=value; end
info.Name="Vrykul";
RaceInfoByFileString.VRYKULHORDE=info; end

do local info = {};
for key,value in pairs(RaceInfoByFileString.HUMAN or {}) do info[key]=value; end
info.Name="Forgotten";
RaceInfoByFileString.THINHUMAN=info; end

do local info = {};
for key,value in pairs(RaceInfoByFileString.ORC or {}) do info[key]=value; end
info.Name="Forgotten";
RaceInfoByFileString.THINHUMANHORDE=info; end

-- Forgotten presentation: keep the donor's shared Human tables intact.
for _, token in ipairs({"THINHUMAN", "THINHUMANHORDE"}) do
    local info = RaceInfoByFileString[token];
    info.Description = (info.Description or ""):gsub("[Hh]umanity", "the Forgotten")
        :gsub("[Hh]umans?", "Forgotten");
    for key, value in pairs(info) do
        if type(value) == "table" and value.name then
            local spell = {};
            for field, part in pairs(value) do spell[field] = part; end
            spell.name = spell.name:gsub("[Hh]umans?", "Forgotten");
            info[key] = spell;
        end
    end
end

RaceInfoByFileString.SETHRAKALLIANCE = {Name="Sethrak", Description="These serpentine adventurers have joined the Alliance."};

RaceInfoByFileString.GNOLLHORDE = {Name="Gnoll", Description="These resourceful scavengers have joined the Horde."};

do local info = {};
for key,value in pairs(RaceInfoByFileString.ORC or {}) do info[key]=value; end
info.Name="Ogre";
RaceInfoByFileString.OGREHORDE=info; end

RaceInfoByFileString.OGREALLIANCE = {Name="Ogre", Description="These mighty adventurers have joined the Alliance."};

RaceInfoByFileString.SABERONHORDE = {Name="Saberon", Description="Fierce feline hunters from Draenor, these Saberon have joined the Horde."};

RaceInfoByFileString.JINYUALLIANCE = {Name="Jinyu", Description="River Jinyu and Ankoan adventurers allied with the Alliance."};

RaceInfoByFileString.DRAKKINALLIANCE = {Name="Drakkin", Description="Drakkin adventurers of the Alliance."};

RaceInfoByFileString.DRAKKINHORDE = {Name="Drakkin", Description="Drakkin adventurers of the Horde."};

RaceInfoByFileString.ARAKKOAHORDE = {Name="Arakkoa", Description="Winged people of Draenor's Skettis, outcast by their own kind and now sworn to the Horde."};

RaceInfoByFileString.DRAKONIDALLIANCE = {Name="Drakonid", Description="Scaled dragonkin who have joined the Alliance."};

RaceInfoByFileString.DRAKONIDHORDE = {Name="Drakonid", Description="Scaled dragonkin who have joined the Horde."};

-- GENERATED by tools/race_racials_update.py: English racial lines for the character creator.
do
local RACIALS = {
    SETHRAK = {
        {name = "Static Coil", icon = "Spell_Nature_ChainLightning", description = "Discharges electricity around you, dealing Nature damage to enemies within 8 yards and slowing them by 40% for 6 sec."},
        {name = "Scaled Hide", icon = "Spell_Shadow_UnholyStrength", description = "Armor from equipped items increased by 2%."},
        {name = "Serpentine Reflexes", icon = "Ability_Racial_ShadowMeld", description = "Dodge chance increased by 1%."},
        {name = "Stormblood", icon = "Spell_Nature_SpiritArmor", description = "Nature damage and healing done increased by 1%."},
        {name = "Venomous Constitution", icon = "Spell_Nature_SpiritArmor", description = "Duration of Poison effects on you reduced by 15%."},
    },
    EREDAR = {
        {name = "Felblood Surge", icon = "Spell_Nature_BloodLust", description = "Increases haste by 10% for 10 sec."},
        {name = "Man'ari Blood", icon = "Spell_Shadow_ShadowBolt", description = "Shadow and Fire damage dealt increased by 1%."},
        {name = "Demonic Resilience", icon = "Spell_Shadow_DetectInvisibility", description = "Shadow and Fire damage taken reduced by 1%."},
        {name = "Unbroken Will", icon = "Spell_Shadow_RaiseDead", description = "Duration of fear effects on you reduced by 10%."},
        {name = "Forbidden Knowledge", icon = "Trade_Engraving", description = "Enchanting skill increased by 5."},
    },
    NIGHTBORNE = {
        {name = "Arcane Pulse", icon = "ability_racial_forceshield", description = "Deals Arcane damage to enemies within 8 yards and slows them by 80% for 8 sec."},
        {name = "Magical Affinity", icon = "ability_racial_arcaneaffinity", description = "Magical damage dealt increased by 1%."},
        {name = "Arcane Resistance", icon = "ability_racial_magicalresistance", description = "Arcane damage taken reduced by 1%."},
        {name = "Ancient History", icon = "ability_racial_ancienthistory", description = "Inscription skill increased by 5."},
        {name = "Cantrips", icon = "INV_Misc_Rune_01", description = "Conjure up a mailbox, allowing you mail access for 1.5 min. (Other players can use it too.)"},
    },
    PANDAREN = {
        {name = "Quaking Palm", icon = "pandarenracial_quiveringpain", description = "Incapacitates an enemy for 4 sec. Damage may break the effect."},
        {name = "Epicurean", icon = "pandarenracial_epicurean", description = "Well Fed stat bonuses are doubled."},
        {name = "Gourmand", icon = "pandarenracial_gourmand", description = "Cooking skill increased by 5."},
        {name = "Bouncy", icon = "pandarenracial_bouncy", description = "Fall damage reduced by roughly half."},
        {name = "Inner Peace", icon = "INV_Misc_Fork&Knife", description = "You earn twice as much rested experience."},
    },
    VOIDELF = {
        {name = "Entropic Embrace", icon = "ability_racial_entropicembrace", description = "Your damaging and healing abilities have a chance to increase damage and healing done by 5% for 12 sec."},
        {name = "Preternatural Calm", icon = "ability_racial_preturnaturalcalm", description = "Spellcasting is not delayed by taking damage."},
        {name = "Chill of Night", icon = "ability_racial_chillofnight", description = "Shadow damage taken reduced by 1%."},
        {name = "Spatial Rift", icon = "Spell_Arcane_Blink", description = "Tear a rift in space up to 35 yards ahead. Reactivate this ability within 8 sec to teleport through the rift. (Recharges over 3 min; the rift has no visual in WotLK.)"},
        {name = "Ethereal Connection", icon = "Spell_Nature_UnyeildingStamina", description = "Reduces the cost of Transmogrification by 50%."},
    },
    VULPERA = {
        {name = "Bag of Tricks", icon = "ability_racial_bagoftricks", description = "Pull a trick from your bag. On an enemy: deals damage and slows by 80% for 4 sec. On an ally: heals and grants 20% movement speed for 4 sec."},
        {name = "Nose for Trouble", icon = "ability_racial_nosefortrouble", description = "The first hit you take from an enemy is reduced by 5% of your maximum health. Rearms after 30 sec."},
        {name = "Fire Resistance", icon = "ability_racial_fireresist", description = "Fire damage taken reduced by 2%."},
        {name = "Make Camp", icon = "Spell_Fire_Fire", description = "Make a camp at this location. Can only be used outdoors. The camp lasts 1 hour."},
        {name = "Return to Camp", icon = "INV_Misc_Rune_01", description = "Return to your camp."},
        {name = "Rummage Your Bag", icon = "INV_Ammo_Snowball", description = "Change the contents of your Bag of Tricks (Physical, Fire or Frost). Now where did you put that...?"},
        {name = "Alpaca Saddlebags", icon = "Spell_Nature_UnyeildingStamina", description = "Grants an 8 slot Woolen Bag once. (WotLK cannot widen the backpack by 8 slots.)"},
    },
    LIGHTFORGEDDRAENEI = {
        {name = "Light's Judgment", icon = "Spell_Holy_RighteousFury", description = "Calls down Holy energy on the target after 3 sec, damaging enemies within 10 yards."},
        {name = "Light's Reckoning", icon = "ability_racial_finalverdict", description = "On death, you erupt with Light, damaging enemies and healing allies within 15 yards."},
        {name = "Holy Providence", icon = "ability_racial_holyresistance", description = "Holy damage taken reduced by 1% and healing done increased by 1%."},
        {name = "Demonbane", icon = "ability_racial_demonbane", description = "Experience gained from killing demons increased by 20%."},
        {name = "Forge of Light", icon = "Trade_BlackSmithing", description = "Summon a Forge of Light for 2 min, enabling Blacksmithing and Engineering, and raise your Blacksmithing skill by 5."},
    },
    ZANDALARITROLL = {
        {name = "Regeneratin'", icon = "ability_racial_regeneratin", description = "Channel for 6 sec to restore 50% of your maximum health. Direct damage interrupts the channel; periodic damage does not."},
        {name = "City of Gold", icon = "ability_racial_cityofgold", description = "Gold found on creatures increased by 2%."},
        {name = "Pterrordax Swoop", icon = "ability_racial_pterrordaxswoop", description = "Spread your arms and glide, slowing your fall for 20 sec."},
        {name = "Embrace of the Loa", icon = "Spell_Holy_FlashHeal", description = "Choose which Loa you embrace, gaining its boon. You can change your Loa once every 5 days."},
    },
    DARKIRONDWARF = {
        {name = "Fireblood", icon = "ability_racial_fireblood", description = "Removes all Poison, Disease, Curse, Magic and Bleed effects and increases your primary stats by 2% for 8 sec, plus 1% for each effect removed (up to 5)."},
        {name = "Forged in Flames", icon = "ability_racial_foregedinflames", description = "Physical damage taken reduced by 1%."},
        {name = "Mass Production", icon = "ability_racial_massproduction", description = "Blacksmithing skill increased by 5."},
        {name = "Mole Machine", icon = "Trade_BlackSmithing", description = "Climb into a Mole Machine and burrow to a destination of your choice. (Teleports only you; usable outside combat and instances.)"},
        {name = "Dungeon Delver", icon = "Trade_BlackSmithing", description = "Movement speed increased by 4% while indoors."},
    },
    DRACTHYR = {
        {name = "Wing Buffet", icon = "ability_racial_wingbuffet", description = "Knocks enemies in front of you away."},
        {name = "Glide", icon = "ability_racial_glide", description = "Spread your wings and glide, slowing your fall for 10 sec."},
        {name = "Awakened", icon = "ability_racial_awakened", description = "Damage dealt increased by 3%. (Mastery has no WotLK equivalent.)"},
        {name = "Discerning Eye", icon = "ability_evoker_discerningeye", description = "Herbalism and Mining skill increased by 2."},
        {name = "Soar", icon = "Ability_Rogue_Sprint", description = "Surge forward, increasing movement speed by 60% and slowing your fall for 6 sec. (Ground-bound: WotLK has no free flight.)"},
        {name = "Visage", icon = "Spell_Nature_UnyeildingStamina", description = "Assume your visage, a mortal form. Use again to return to dracthyr form."},
        {name = "Chosen Identity", icon = "Spell_Nature_UnyeildingStamina", description = "Choose the mortal race your Visage takes."},
    },
    MAGHAR = {
        {name = "Ancestral Call", icon = "Spell_Nature_AncestralGuardian", description = "Calls upon the strength of your uncorrupted ancestors,  increasing your attack power by $s1 and your spell damage by $s2. Lasts $d."},
        {name = "Savage Blood", icon = "Ability_Rogue_BloodyEye", description = "Your untainted blood grants a $s1% chance to resist Curse,  Disease and Poison effects."},
        {name = "Sympathetic Vigor", icon = "Ability_Hunter_BeastCall02", description = "Your bond with the wilds of Draenor increases your pet\u2019s maximum health by $s1%."},
        {name = "Unwavering Will", icon = "Spell_Holy_UnyieldingFaith", description = "Your unbroken spirit reduces the duration of Stun effects by an additional $s1%."},
    },
    HIGHMOUNTAINTAUREN = {
        {name = "Bull Rush", icon = "ability_racial_bullrush", description = "Charge forward for 1 sec, knocking enemies in your path down for 1.5 sec."},
        {name = "Mountaineer", icon = "ability_racial_mountaineer", description = "Damage dealt and healing done increased by 1% and damage taken reduced by 1% (Versatility has no WotLK equivalent)."},
        {name = "Rugged Tenacity", icon = "ability_racial_ruggedtenacity", description = "Reduces each hit you take by an amount that grows with your Stamina."},
        {name = "Pride of Ironhorn", icon = "Spell_Nature_Earthquake", description = "Increases your Mining skill by 5. (The retail Deftness mining speed bonus is not implemented.)"},
        {name = "Waste Not, Want Not", icon = "Spell_Nature_UnyeildingStamina", description = "You have a chance to loot additional meat and fish."},
    },
    MECHAGNOME = {
        {name = "Combat Analysis", icon = "ability_racial_combatanalysis", description = "Every 5 sec in combat, gain 1% to all stats, stacking up to 10 times. Stacks fade soon after combat ends."},
        {name = "Emergency Failsafe", icon = "ability_racial_rearm", description = "Falling below 20% health restores 15% of your maximum health. Can occur once every 2.5 min."},
        {name = "Skeleton Pinkie", icon = "ability_racial_skeletonpinkie", description = "You are able to pick locks."},
        {name = "Mastercraft", icon = "Trade_BlackSmithing", description = "You function as a personal Blacksmithing Anvil, Cooking Fire, and Mining Forge."},
        {name = "Hyper Organic Light Originator", icon = "Spell_Shadow_Teleport", description = "Summon Organic Light duplicates to distract your foes for 15 sec."},
    },
    EARTHEN = {
        {name = "Azerite Surge", icon = "ability_earthen_azeritesurge", description = "After 2.5 sec, unleash a surge of Fire damage on enemies within 15 yards. At level 40 the surge also heals allies, and at level 70 it additionally strikes the healthiest enemy."},
        {name = "Titan-Wrought Frame", icon = "ability_earthen_titanwroughtframe", description = "Armor from equipped items increased by 10%."},
        {name = "Wide-Eyed Wonder", icon = "ability_earthen_wideeyedwonder", description = "Experience gained from exploring increased by 200%."},
        {name = "Hyper Productive", icon = "ability_earthen_hyperproductive", description = "Herbalism, Mining and Skinning skill increased by 3."},
        {name = "Ingest Minerals", icon = "Spell_Nature_Earthquake", description = "Consume a gem to gain an Earthen Well Fed benefit for 1 hour: Ruby (red/orange) Critical Strike, Sapphire (blue) damage and healing, Amber (yellow) Stamina, Emerald (green) Haste, Onyx (purple/prismatic) attack and spell power."},
        {name = "Quiet Contemplation", icon = "INV_Misc_Fork&Knife", description = "Draws upon your inner energy, restoring 35% of your health and mana over 20 sec. You must remain seated."},
    },
    EARTHENHORDE = {
        {name = "Azerite Surge", icon = "ability_earthen_azeritesurge", description = "After 2.5 sec, unleash a surge of Fire damage on enemies within 15 yards. At level 40 the surge also heals allies, and at level 70 it additionally strikes the healthiest enemy."},
        {name = "Titan-Wrought Frame", icon = "ability_earthen_titanwroughtframe", description = "Armor from equipped items increased by 10%."},
        {name = "Wide-Eyed Wonder", icon = "ability_earthen_wideeyedwonder", description = "Experience gained from exploring increased by 200%."},
        {name = "Hyper Productive", icon = "ability_earthen_hyperproductive", description = "Herbalism, Mining and Skinning skill increased by 3."},
        {name = "Ingest Minerals", icon = "Spell_Nature_Earthquake", description = "Consume a gem to gain an Earthen Well Fed benefit for 1 hour: Ruby (red/orange) Critical Strike, Sapphire (blue) damage and healing, Amber (yellow) Stamina, Emerald (green) Haste, Onyx (purple/prismatic) attack and spell power."},
        {name = "Quiet Contemplation", icon = "INV_Misc_Fork&Knife", description = "Draws upon your inner energy, restoring 35% of your health and mana over 20 sec. You must remain seated."},
    },
    HARANIR = {
        {name = "Thorn Bloom", icon = "inv_12_haranir_ability_thornbloom", description = "Thorns erupt around the target, damaging up to 8 enemies within 8 yards and healing up to 8 allies, pulsing 3 times over 4 sec."},
        {name = "Lash Out", icon = "Spell_Nature_UnyeildingStamina", description = "Critical strike damage and healing increased by 1%."},
        {name = "Subterranean Predator", icon = "inv_12_haranir_ability_subterraneanpredator", description = "Experience from Beasts and Elementals increased by 10% and damage dealt to them increased by 1%. (WotLK has no Aberration type.)"},
        {name = "One with Nature", icon = "inv_12_haranir_ability_onewithnature", description = "Herbalism skill increased by 5."},
        {name = "Rootwalking", icon = "Spell_Nature_HealingTouch", description = "Perform a ritualistic dance to travel through the roots to the World Tree. (Retail goes to the Cradle in Harandar and has no cooldown.)"},
    },
    HARANIRHORDE = {
        {name = "Thorn Bloom", icon = "inv_12_haranir_ability_thornbloom", description = "Thorns erupt around the target, damaging up to 8 enemies within 8 yards and healing up to 8 allies, pulsing 3 times over 4 sec."},
        {name = "Lash Out", icon = "Spell_Nature_UnyeildingStamina", description = "Critical strike damage and healing increased by 1%."},
        {name = "Subterranean Predator", icon = "inv_12_haranir_ability_subterraneanpredator", description = "Experience from Beasts and Elementals increased by 10% and damage dealt to them increased by 1%. (WotLK has no Aberration type.)"},
        {name = "One with Nature", icon = "inv_12_haranir_ability_onewithnature", description = "Herbalism skill increased by 5."},
        {name = "Rootwalking", icon = "Spell_Nature_HealingTouch", description = "Perform a ritualistic dance to travel through the roots to the World Tree. (Retail goes to the Cradle in Harandar and has no cooldown.)"},
    },
    SKYBORNE = {
        {name = "Skyborne Wings", icon = "Spell_Magic_FeatherFall", description = "Fall damage greatly reduced. Use Skyborne Glide to slow a fall."},
        {name = "Skyborne Glide", icon = "Spell_Magic_FeatherFall", description = "Spread your wings and glide, slowing your fall for 10 sec."},
        {name = "Edict of the High Order", icon = "Spell_Nature_BloodLust", description = "Increases melee, ranged and spell haste by 10% for 10 sec."},
        {name = "Ordered Magic", icon = "Spell_Nature_EnchantArmor", description = "Magical damage dealt increased by 1%."},
        {name = "Ordered Magic", icon = "Spell_Nature_EnchantArmor", description = "Healing done increased by 1%."},
        {name = "Disciplined Mind", icon = "Spell_Nature_EnchantArmor", description = "Duration of silence and interrupt lockouts on you reduced by 10%."},
        {name = "Arcane Scholarship", icon = "Trade_Engraving", description = "Enchanting skill increased by 5."},
    },
    SKYBORNEHORDE = {
        {name = "Skyborne Wings", icon = "Spell_Magic_FeatherFall", description = "Fall damage greatly reduced. Use Skyborne Glide to slow a fall."},
        {name = "Skyborne Glide", icon = "Spell_Magic_FeatherFall", description = "Spread your wings and glide, slowing your fall for 10 sec."},
        {name = "Gale Step", icon = "Ability_Rogue_Sprint", description = "Increases movement speed by 40% for 6 sec."},
        {name = "Windborne Reflexes", icon = "Ability_Racial_ShadowMeld", description = "Dodge chance increased by 1%."},
        {name = "Swift as the Gale", icon = "Ability_Rogue_Sprint", description = "Haste increased by 1%."},
        {name = "Stormborn", icon = "Spell_Nature_SpiritArmor", description = "Nature damage taken reduced by 1%."},
    },
    NAGAHORDE = {
        {name = "Coiling Grasp", icon = "Spell_Nature_StrangleVines", description = "Immobilizes the target for 2 sec."},
        {name = "Scaled Hide", icon = "Spell_Shadow_UnholyStrength", description = "Armor from equipped items increased by 2%."},
        {name = "Highborne Legacy", icon = "Spell_Nature_EnchantArmor", description = "Magical damage dealt increased by 1%."},
        {name = "Children of the Depths", icon = "Ability_Racial_ShadowMeld", description = "Swim speed increased by 50% and you can breathe underwater indefinitely."},
        {name = "Serpentine Weaponry", icon = "INV_Axe_02", description = "Expertise with swords and polearms increased by 3."},
    },
    TUSKARR = {
        {name = "Harpoon Toss", icon = "Ability_Throw", description = "Hurl a harpoon up to 30 yards, dealing Physical damage and slowing the target by 50% for 6 sec."},
        {name = "Thick Blubber", icon = "Spell_Nature_WispSplode", description = "Stamina increased by 1% and Frost damage taken reduced by 1%."},
        {name = "Snowstrider", icon = "Spell_Nature_WispSplode", description = "Duration of movement-slowing effects on you reduced by 10%."},
        {name = "Master Angler", icon = "Trade_Fishing", description = "Fishing skill increased by 15."},
        {name = "Hearty Meals", icon = "INV_Misc_Fork&Knife", description = "Well Fed bonuses are 10% stronger."},
    },
    VRYKUL = {
        {name = "Runic Warcry", icon = "Ability_Warrior_BattleShout", description = "Increases melee, ranged and spell haste by 10% for 10 sec."},
        {name = "Giant's Blood", icon = "Spell_Nature_UnyeildingStamina", description = "Strength and Stamina increased by 1%."},
        {name = "Runic Heritage", icon = "Ability_Warrior_BattleShout", description = "Critical strike chance increased by 1%."},
        {name = "Iron Will", icon = "Spell_Nature_UnyeildingStamina", description = "Duration of stun effects on you reduced by 10%."},
        {name = "Runecarver", icon = "Trade_BlackSmithing", description = "Blacksmithing skill increased by 5."},
    },
    VRYKULHORDE = {
        {name = "Runic Warcry", icon = "Ability_Warrior_BattleShout", description = "Increases melee, ranged and spell haste by 10% for 10 sec."},
        {name = "Giant's Blood", icon = "Spell_Nature_UnyeildingStamina", description = "Strength and Stamina increased by 1%."},
        {name = "Runic Heritage", icon = "Ability_Warrior_BattleShout", description = "Critical strike chance increased by 1%."},
        {name = "Iron Will", icon = "Spell_Nature_UnyeildingStamina", description = "Duration of stun effects on you reduced by 10%."},
        {name = "Runecarver", icon = "Trade_BlackSmithing", description = "Blacksmithing skill increased by 5."},
    },
    THINHUMAN = {
        {name = "Desperate Flight", icon = "Ability_Rogue_Sprint", description = "Removes roots and snares and increases movement speed by 20% for 6 sec."},
        {name = "Wiry Frame", icon = "Ability_Racial_ShadowMeld", description = "Dodge chance increased by 1%."},
        {name = "Nervous Energy", icon = "Ability_Rogue_Sprint", description = "Haste increased by 1%."},
        {name = "Make Do", icon = "INV_Misc_Fork&Knife", description = "Food, drink and bandages restore 10% more health or mana."},
        {name = "Field Dressing", icon = "Spell_Holy_SealOfSacrifice", description = "First Aid skill increased by 15 (bandage healing is covered by Make Do)."},
    },
    THINHUMANHORDE = {
        {name = "Desperate Flight", icon = "Ability_Rogue_Sprint", description = "Removes roots and snares and increases movement speed by 20% for 6 sec."},
        {name = "Wiry Frame", icon = "Ability_Racial_ShadowMeld", description = "Dodge chance increased by 1%."},
        {name = "Nervous Energy", icon = "Ability_Rogue_Sprint", description = "Haste increased by 1%."},
        {name = "Make Do", icon = "INV_Misc_Fork&Knife", description = "Food, drink and bandages restore 10% more health or mana."},
        {name = "Field Dressing", icon = "Spell_Holy_SealOfSacrifice", description = "First Aid skill increased by 15 (bandage healing is covered by Make Do)."},
    },
    OGREHORDE = {
        {name = "Headbutt", icon = "Ability_Warrior_DecisiveStrike", description = "Stuns a nearby enemy for 2 sec."},
        {name = "Brute Strength", icon = "Spell_Nature_UnyeildingStamina", description = "Strength increased by 2%."},
        {name = "Thick Hide", icon = "Spell_Shadow_UnholyStrength", description = "Armor from equipped items increased by 2%."},
        {name = "Heavy Hands", icon = "INV_Axe_02", description = "Expertise with maces and fist weapons increased by 3."},
        {name = "Ogre Cuisine", icon = "Spell_Fire_Fire", description = "Cooking skill increased by 5."},
    },
    OGREALLIANCE = {
        {name = "Headbutt", icon = "Ability_Warrior_DecisiveStrike", description = "Stuns a nearby enemy for 2 sec."},
        {name = "Brute Strength", icon = "Spell_Nature_UnyeildingStamina", description = "Strength increased by 2%."},
        {name = "Thick Hide", icon = "Spell_Shadow_UnholyStrength", description = "Armor from equipped items increased by 2%."},
        {name = "Heavy Hands", icon = "INV_Axe_02", description = "Expertise with maces and fist weapons increased by 3."},
        {name = "Ogre Cuisine", icon = "Spell_Fire_Fire", description = "Cooking skill increased by 5."},
    },
    SETHRAKALLIANCE = {
        {name = "Static Coil", icon = "Spell_Nature_ChainLightning", description = "Discharges electricity around you, dealing Nature damage to enemies within 8 yards and slowing them by 40% for 6 sec."},
        {name = "Scaled Hide", icon = "Spell_Shadow_UnholyStrength", description = "Armor from equipped items increased by 2%."},
        {name = "Serpentine Reflexes", icon = "Ability_Racial_ShadowMeld", description = "Dodge chance increased by 1%."},
        {name = "Stormblood", icon = "Spell_Nature_SpiritArmor", description = "Nature damage and healing done increased by 1%."},
        {name = "Venomous Constitution", icon = "Spell_Nature_SpiritArmor", description = "Duration of Poison effects on you reduced by 15%."},
    },
    GNOLLHORDE = {
        {name = "Savage Bite", icon = "Ability_GhoulFrenzy", description = "Bite the target, dealing Physical damage and causing it to bleed for 6 sec."},
        {name = "Pack Hunter", icon = "Ability_Racial_ShadowMeld", description = "Critical strike chance increased by 1%."},
        {name = "Keen Nose", icon = "Ability_Tracking", description = "Stealth detection increased."},
        {name = "Scavenger", icon = "INV_Misc_Pelt_Wolf_01", description = "Skinning skill increased by 5."},
        {name = "Scrappy", icon = "Spell_Nature_UnyeildingStamina", description = "Duration of bleeds on you reduced by 10% and bleed damage taken reduced by 1%."},
    },
    SABERONHORDE = {
        {name = "Pounce", icon = "Ability_Druid_Dash", description = "Leap to an enemy within 15 yards and daze it for 2 sec."},
        {name = "Predatory Instincts", icon = "Ability_Racial_ShadowMeld", description = "Critical strike chance increased by 1%."},
        {name = "Feline Agility", icon = "Ability_Racial_ShadowMeld", description = "Dodge chance increased by 1%."},
        {name = "Hunter's Pace", icon = "Ability_Rogue_Sprint", description = "Movement speed increased by 5% while out of combat."},
        {name = "Thick Fur", icon = "Spell_Shadow_UnholyStrength", description = "Physical damage taken reduced by 1%."},
    },
    JINYUALLIANCE = {
        {name = "Tidal Mend", icon = "INV_Spear_04", description = "Heals you or an ally for 15% of maximum health over 6 sec."},
        {name = "Flow of the River", icon = "Ability_Rogue_Sprint", description = "Haste increased by 1%."},
        {name = "Fluid Footwork", icon = "Ability_Racial_ShadowMeld", description = "Dodge chance increased by 1%."},
        {name = "Riverborn", icon = "Ability_Racial_ShadowMeld", description = "Swim speed increased by 50% and you can breathe underwater indefinitely."},
        {name = "Master Angler", icon = "Trade_Fishing", description = "Fishing skill increased by 15."},
    },
    DRAKKINALLIANCE = {
        {name = "Chromatic Ancestry", icon = "INV_Misc_Head_Dragon_01", description = "Every Drakkin carries the blood of an ancient draconic lineage. Choose a Blood while out of combat; only one can be active at a time, and it also sets the school of your Lesser Dragonbreath."},
        {name = "Lesser Dragonbreath", icon = "INV_Misc_Head_Dragon_01", description = "Exhale draconic energy in a cone, dealing damage in the school of your active Blood and exposing enemies for 6 sec, reducing their armor by 5% and their magic resistances by 20."},
        {name = "Drakkin Together Strong", icon = "Spell_Holy_WordFortitude", description = "Party members within 30 yards gain 1% Stamina for each other Drakkin in your party, up to 4%."},
        {name = "Ancient Broodblood", icon = "Spell_Holy_AshesToAshes", description = "When struck below 30% health, your draconic instincts awaken, increasing movement speed and healing received by 10% for 8 sec. Can occur once every 60 sec."},
    },
    DRAKKINHORDE = {
        {name = "Chromatic Ancestry", icon = "INV_Misc_Head_Dragon_01", description = "Every Drakkin carries the blood of an ancient draconic lineage. Choose a Blood while out of combat; only one can be active at a time, and it also sets the school of your Lesser Dragonbreath."},
        {name = "Lesser Dragonbreath", icon = "INV_Misc_Head_Dragon_01", description = "Exhale draconic energy in a cone, dealing damage in the school of your active Blood and exposing enemies for 6 sec, reducing their armor by 5% and their magic resistances by 20."},
        {name = "Drakkin Together Strong", icon = "Spell_Holy_WordFortitude", description = "Party members within 30 yards gain 1% Stamina for each other Drakkin in your party, up to 4%."},
        {name = "Ancient Broodblood", icon = "Spell_Holy_AshesToAshes", description = "When struck below 30% health, your draconic instincts awaken, increasing movement speed and healing received by 10% for 8 sec. Can occur once every 60 sec."},
    },
    ARAKKOAHORDE = {
        {name = "Outcast's Curse", icon = "Spell_Shadow_DetectInvisibility", description = "The curse of Sethe has hardened you against the dark. Reduces the damage taken by Shadow spells by $s1%."},
        {name = "Feathered Descent", icon = "INV_Feather_01", description = "Your feathers slow your fall. Reduces damage from falling."},
        {name = "Lore of Skettis", icon = "INV_Enchant_EssenceEternalLarge", description = "The secrets of Skettis sharpen your mind. Intellect increased by $s1%."},
        {name = "Flight of the Raven", icon = "Spell_Magic_FeatherFall", description = "Call on the memory of your winged ancestors: movement speed increased by $s1% and you fall slowly for $d."},
        {name = "Skyward Glide", icon = "Ability_Druid_FlightForm", description = "Leap into the air and glide forward on spread wings, falling slowly for $d."},
    },
    DRAKONIDALLIANCE = {
        {name = "Draconic Charge", icon = "Ability_Warrior_Charge", description = "Charge forward, knocking enemies aside and stunning the first enemy struck for 1 sec. On landing you slam the ground, damaging enemies within 8 yards and slowing them by 50% for 4 sec."},
        {name = "Draconic Hide", icon = "Spell_Holy_Devotion", description = "Increases armor from items by 3% and reduces physical damage taken by 2%."},
        {name = "Dragonkin", icon = "INV_Misc_Head_Dragon_01", description = "Increases damage dealt to Dragonkin by 3%."},
        {name = "Treasure Hoarder", icon = "INV_Misc_Bag_11", description = "Increases gold found on creatures by 5%."},
    },
    DRAKONIDHORDE = {
        {name = "Draconic Charge", icon = "Ability_Warrior_Charge", description = "Charge forward, knocking enemies aside and stunning the first enemy struck for 1 sec. On landing you slam the ground, damaging enemies within 8 yards and slowing them by 50% for 4 sec."},
        {name = "Draconic Hide", icon = "Spell_Holy_Devotion", description = "Increases armor from items by 3% and reduces physical damage taken by 2%."},
        {name = "Dragonkin", icon = "INV_Misc_Head_Dragon_01", description = "Increases damage dealt to Dragonkin by 3%."},
        {name = "Treasure Hoarder", icon = "INV_Misc_Bag_11", description = "Increases gold found on creatures by 5%."},
    },
}
for token, spells in pairs(RACIALS) do
    local info = {}
    for key, value in pairs(RaceInfoByFileString[token] or {Name = token, Description = ""}) do info[key] = value end
    for i = 1, 8 do info["Spell_" .. i] = nil end
    for i, spell in ipairs(spells) do info["Spell_" .. i] = spell end
    RaceInfoByFileString[token] = info
end
end

RaceInfoByFileString.SLIMEGIANTALLIANCE = {Name="Slime Giant", Description="Slime Giants who have joined the Alliance."};

RaceInfoByFileString.SLIMEGIANTHORDE = {Name="Slime Giant", Description="Slime Giants who have joined the Horde."};

RaceInfoByFileString.CENTAURALLIANCE={Name="Centaur", Description="Centaur of the Alliance. Gallop across the land and take bird form in the sky."};

RaceInfoByFileString.CENTAURHORDE={Name="Centaur", Description="Centaur of the Horde. Gallop across the land and take bird form in the sky."};

RaceInfoByFileString.KYRIANALLIANCE={Name="Kyrian", Description="Kyrian of the Alliance."};

RaceInfoByFileString.VENTHYRHORDE={Name="Venthyr", Description="Venthyr of the Horde."};

RaceInfoByFileString.ETHEREALALLIANCE={Name="Ethereal",Description="Customize your Ethereal Darkweaver and Dreadnaught forms independently. Use Ethereal Two Forms to change form while retaining your abilities and equipment."};

RaceInfoByFileString.ETHEREALHORDE={Name="Ethereal",Description="Customize your Ethereal Darkweaver and Dreadnaught forms independently. Use Ethereal Two Forms to change form while retaining your abilities and equipment."};

-- Character info fixes (wowdecomp)
-- The base race table is Spanish; the localization pass above only translates racials that have an
-- ABILITY_INFO_* string, and leaves the Blood Elf entry untouched. Races cloned from a donor (Tuskarr from Dwarf,
-- Naga/Vrykul/Ogre from Orc or Human) keep the donor's description. Forum reports, 2026-12-19.
do
    local racials = {
        ["Diplomacia"] = {"Diplomacy", "Reputation gains increased by 10%."},
        ["Diplomacy"] = {"Diplomacy", "Reputation gains increased by 10%."},
        ["Espíritu de Fuego Fatuo"] = {"Wisp Spirit", "Transform into a wisp upon death, increasing movement speed by 75%."},
        ["Wisp Spirit"] = {"Wisp Spirit", "Transform into a wisp upon death, increasing movement speed by 75%."},
        ["El Vudú Zalamero"] = {"Da Voodoo Shuffle", "Reduces the duration of all movement impairing effects by 15%. Trolls be flippin' out!"},
        ["Da Voodoo Shuffle"] = {"Da Voodoo Shuffle", "Reduces the duration of all movement impairing effects by 15%. Trolls be flippin' out!"},
        ["Torrente Arcano"] = {"Arcane Torrent", "Silences all enemies within 8 yards for 2 sec and restores 6% of your mana."},
        ["Afinidad Arcana"] = {"Arcane Affinity", "Enchanting skill increased by 10."},
        ["Resistencia Mágica"] = {"Magic Resistance", "Reduces the chance to be hit by spells by 2%."},
    };
    local seen = {};
    for _, info in pairs(RaceInfoByFileString or {}) do
        if type(info) == "table" then
            for key, spell in pairs(info) do
                local english = type(spell) == "table" and spell.name and racials[spell.name];
                if english and not seen[spell] then
                    seen[spell] = true;
                    spell.name, spell.description = english[1], english[2];
                end
            end
        end
    end
    if RaceInfoByFileString and RaceInfoByFileString.BLOODELF then
        RaceInfoByFileString.BLOODELF.Name = "Blood Elf";
    end

    local descriptions = {
        TUSKARR = "The walrus-folk of Northrend's frozen shores live by the hunt and the catch. Generous to friends and "
            .. "patient in hardship, tuskarr adventurers now sail with the Alliance.",
        NAGAHORDE = "Once the Highborne of ancient Kalimdor, the naga were reshaped beneath the waves after the Sundering. "
            .. "Those who have broken with Azshara's service now fight alongside the Horde.",
        VRYKUL = "Towering descendants of the titans' iron giants, the vrykul of Northrend prize strength, honor and "
            .. "glorious battle. These warriors have sworn their axes to the Alliance.",
        VRYKULHORDE = "Towering descendants of the titans' iron giants, the vrykul of Northrend prize strength, honor and "
            .. "glorious battle. These warriors have sworn their axes to the Horde.",
        OGREHORDE = "Massive and fearsome, ogres respect power above all else. These brutes have found worthy chieftains "
            .. "among the Horde.",
    };
    for token, text in pairs(descriptions) do
        local source = RaceInfoByFileString and RaceInfoByFileString[token];
        if source then
            local info = {};
            for key, value in pairs(source) do info[key] = value; end
            info.Description = text;
            RaceInfoByFileString[token] = info;
        end
    end

    -- Racial lists for races whose entry is (re)defined after the RACIALS pass, or never had one. Texts mirror the
    -- server spells: EsteriaWoW tools/race_racials.py, slime_centaur_racials.py, kyrian_racials.cpp, darkfallen SQL.
    local function kit(...)
        local spells = {};
        for i = 1, select("#", ...), 3 do
            local name, icon, description = select(i, ...);
            spells[#spells + 1] = {name = name, icon = icon, description = description};
        end
        return spells;
    end
    local kits = {};
    kits.KULTIRAN = kit(
        "Haymaker", "Ability_Druid_Bash", "Wind up a punch for 1.5 sec, then knock the target back and stun it for 3 sec. 2.5 min cooldown.",
        "Brush It Off", "Ability_Warrior_ShieldWall", "When a single hit deals more than 5% of your maximum health, 10% of that damage is dealt to you over 6 sec instead.",
        "Child of the Sea", "Spell_Frost_SummonWaterElemental", "Swim speed increased by 50% and you can breathe underwater indefinitely.",
        "Jack of All Trades", "Trade_Engineering", "All profession skills increased by 10.");
    kits.VENTHYRHORDE = kit(
        "Door of Shadows", "Spell_Shadow_Teleport", "Step through the shadows to a location up to 30 yards away after 1.5 sec. Taking damage interrupts the cast. 2 min cooldown.",
        "Anima Thirst", "Ability_Racial_Cannibalize", "Killing an enemy that yields experience or honor restores 5% of your health and mana.",
        "Masquerade", "Ability_Stealth", "Threat you cause is reduced by 2%.",
        "Sinstone Ledger", "INV_Misc_Coin_02", "Vendor, repair and training costs reduced by 5%.");
    kits.ETHEREALALLIANCE = kit(
        "Phase Shift", "Spell_Nature_Invisibilty", "Partially phase out of reality for 8 sec, increasing your dodge chance by 25% and reducing spell damage taken by 25%. 2 min cooldown.",
        "Energy Being", "Spell_Arcane_ArcaneTorrent", "Maximum mana, rage, energy and runic power increased by 2%.",
        "Arcane Resistance", "Spell_Nature_StarFall", "Arcane spells are 2% less likely to hit you.",
        "Consortium Broker", "INV_Misc_Coin_02", "Items sell to vendors for 10% more.",
        "Ethereal Two Forms", "Spell_Shadow_DetectInvisibility", "Change between your Darkweaver and Dreadnaught forms, keeping your abilities and equipment.");
    kits.ETHEREALHORDE = kits.ETHEREALALLIANCE;
    kits.KYRIANALLIANCE = kit(
        "Ascendant Charge", "Spell_Holy_HolyBolt", "Leap to an enemy within 25 yards, dealing Holy damage, slowing nearby enemies and consecrating the ground. While hovering, dive for more damage. 2 min cooldown.",
        "Ascended Hover", "Spell_Holy_InnerFire", "Spread your wings and hover in the air.",
        "Ascended Wings", "Spell_Holy_PowerWordShield", "Reduces falling damage by 50%.",
        "Purity of Bastion", "Spell_Nature_Purge", "Disease, Poison, and Curse effects last 10% less time.",
        "Virtue of Courage", "Spell_Holy_DevotionAura", "Increases critical strike chance by 1%.",
        "Soul Guide", "Spell_Nature_Sleep", "Move 40% faster as a released spirit.",
        "Steward's Craft", "INV_Misc_Gem_01", "Increases Jewelcrafting skill by 5.");
    kits.SLIMEGIANTALLIANCE = kit(
        "Bouncy", "Spell_Nature_SpiritArmor", "Reduces falling damage by 50%. Damaging falls bounce you upward by 25% of the drop height, up to 12 yards.",
        "Toxic Composition", "Spell_Nature_CorrosiveBreath", "Poison damage taken reduced by 20% and Poison durations reduced by 10%.",
        "Reconstitution", "Spell_Nature_HealingTouch", "Restores 1% of maximum health every 5 sec outside combat, even while moving.",
        "Slime Trail", "Spell_Nature_AbolishMagic", "For 6 sec, leave sticky slimes beneath you that slow enemies within 3 yards by 30% and attack enemies fighting you. 2 min cooldown.");
    kits.SLIMEGIANTHORDE = kits.SLIMEGIANTALLIANCE;
    kits.CENTAURALLIANCE = kit(
        "Gallop", "Ability_Mount_RidingHorse", "Travel on your own hooves at a speed set by your riding training, then take flight as Ohn'ahra with flying training. A party or raid member can ride on your back.",
        "Polearm Specialty", "INV_Weapon_Halberd_10", "Grants 5 Expertise while wielding a polearm.",
        "High Horsepower", "Ability_Warrior_DefensiveStance", "Reduces knockback distance by 20% and knockdown duration by 10%.",
        "Warband Plainsrunner", "Ability_Rogue_Sprint", "After running outside combat for 8 sec, gain 5% movement speed indoors or 10% outdoors, shared with moving party members within 30 yards.",
        "Warcry of the Plains", "Ability_Warrior_BattleShout", "Increases your damage by 5% and nearby party members' damage by 3% for 10 sec. 2 min cooldown.");
    kits.CENTAURHORDE = kits.CENTAURALLIANCE;
    kits.DARKFALLEN = kit(
        "Crimson Thirst", "Spell_Shadow_LifeDrain", "For 10 sec, damaging attacks and spells can restore 4% of maximum health, at most once every 2 sec. 2 min cooldown.",
        "Vampiric Sustenance", "Ability_Racial_Cannibalize", "Feed on a nearby Humanoid or Undead corpse, restoring 7% health every 2 sec for 10 sec.",
        "Children of the Night", "Spell_Shadow_Twilight", "Improved stealth detection and concealment. 10% faster while stealthed, 40% faster while dead.",
        "Shadow Resistance", "Spell_Shadow_DetectInvisibility", "Reduces the chance Shadow spells will hit you by 2%.");
    kits.DARKFALLENHORDE = kits.DARKFALLEN;
    kits.ILLIDARI = kit(
        "Spectral Sight", "Spell_Shadow_DetectInvisibility", "Greatly improves your detection of stealthed and invisible enemies for 10 sec. 2 min cooldown.",
        "Fel Glide", "Spell_Magic_FeatherFall", "Spread your fel wings, slowing your fall for 10 sec. 1 min cooldown.",
        "Demon Slayer", "Spell_Shadow_Metamorphosis", "Damage dealt to demons increased by 5%.",
        "Felborne", "Spell_Fire_FelFire", "Fire and Shadow spells are 2% less likely to hit you.");
    for token, spells in pairs(kits) do
        local info = {};
        for key, value in pairs((RaceInfoByFileString and RaceInfoByFileString[token]) or {Name = token, Description = ""}) do
            info[key] = value;
        end
        for i = 1, 8 do info["Spell_" .. i] = spells[i]; end
        if RaceInfoByFileString then RaceInfoByFileString[token] = info; end
    end
end
