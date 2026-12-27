"""The lightsaber colours. IDs are the position in SABERS + FIRST, so only ever append.

Each entry: slug, item name, tooltip line, core, glow[, loop milliseconds]. A colour is RRGGBB; an animated saber gives a
space-separated list for core and glow (same length) that loops smoothly, and repeating a colour holds it.
A core of None is the glow colour washed out to near white, the film look.
"""
FIRST = 951101
RAINBOW = "FF0000 FFFF00 00FF00 00FFFF 0000FF FF00FF"

SABERS = [
    # Star Wars colours
    ("blue", "Guardian Blue Lightsaber", "The blade of a Jedi Guardian.", None, "1450FF"),
    ("green", "Consular Green Lightsaber", "The blade of a Jedi Consular.", None, "18E028"),
    ("yellow", "Sentinel Yellow Lightsaber", "The blade of a Jedi Sentinel.", None, "FFD800"),
    ("red", "Sith Red Lightsaber", "Its kyber crystal was made to bleed.", None, "FF0C0C"),
    ("purple", "Vaapad Purple Lightsaber", "The blade of a master who walks close to the dark.", None, "9A20FF"),
    ("white", "Purified White Lightsaber", "A bled crystal, healed. It serves no order.", "FFFFFF", "C8D8FF"),
    ("dark", "The Darksaber", "Black as night, edged in white light.", "000000", "E8F0FF"),
    ("orange", "Artisan Orange Lightsaber", "A rare crystal for a rare temperament.", None, "FF6A00"),
    ("cyan", "Mantle Cyan Lightsaber", "The Mantle of the Force.", None, "00D8FF"),
    ("magenta", "Vanguard Magenta Lightsaber", "Carried by few, forgotten by none.", None, "FF20B0"),
    ("indigo", "Seer Indigo Lightsaber", "Its wielder saw this coming.", None, "4A18E8"),
    ("viridian", "Viridian Lightsaber", "Deep green, from an older age of the Republic.", None, "00B070"),
    ("gold", "Temple Guard Gold Lightsaber", "The watch at the temple never ends.", None, "FFB020"),
    ("silver", "Silver Lightsaber", "The pale blade of the old Jedi Order.", None, "90A4B8"),
    ("bronze", "Bronze Lightsaber", "Old as the Mandalorian Wars.", None, "B8682A"),
    ("crimson", "Inquisitor Crimson Lightsaber", "It has hunted Jedi before.", "FF5050", "C00010"),
    # Custom colours
    ("rose", "Rose Lightsaber", "", None, "FF6A9A"),
    ("mint", "Mint Lightsaber", "", None, "50FFB0"),
    ("lime", "Toxic Lime Lightsaber", "", None, "A0FF00"),
    ("ice", "Icecrown Lightsaber", "Cold enough to burn.", "FFFFFF", "70C8FF"),
    ("ember", "Ember Lightsaber", "", "FFE040", "FF2800"),
    ("fel", "Fel Lightsaber", "It whispers in Eredun.", "F0FF60", "30E000"),
    ("frostfire", "Frostfire Lightsaber", "", "FFB050", "0070FF"),
    ("arcane", "Arcane Lightsaber", "", "FFB0FF", "5030FF"),
    ("shadow", "Shadowflame Lightsaber", "", "100018", "9020FF"),
    ("void", "Void Lightsaber", "", "000814", "0050FF"),
    ("blood", "Bloodmoon Lightsaber", "", "140000", "FF0010"),
    ("blight", "Blightcaller Lightsaber", "", "001000", "40FF10"),
    ("solar", "Eclipse Lightsaber", "", "100800", "FFA000"),
    # Animated colours
    ("rgb", "Chroma Lightsaber", "Cycles through every colour.", None, RAINBOW, 6000),
    ("rgbfast", "Overclocked Chroma Lightsaber", "Cycles through every colour, faster.", None, RAINBOW, 1800),
    ("rgbdark", "Chroma Darksaber", "A black blade in a shifting halo.", " ".join(["000000"] * 6), RAINBOW, 6000),
    ("fire", "Living Flame Lightsaber", "", "FFE060 FFB030 FFF090 FFA020", "FF3000 FF7000 FF2000 FF9000", 900),
    ("aurora", "Aurora Lightsaber", "", None, "00FF90 00D0FF 6040FF 00D0FF", 7000),
    ("nebula", "Nebula Lightsaber", "", None, "3020FF A020FF FF30A0 A020FF", 7000),
    ("sunset", "Sunset Lightsaber", "", None, "FFB000 FF5000 FF2080 FF5000", 7000),
    ("ocean", "Great Sea Lightsaber", "", None, "0030FF 0090FF 00FFD0 0090FF", 6000),
    ("conflict", "Conflicted Lightsaber", "Torn between the light and the dark.", None, "1450FF 1450FF FF0C0C FF0C0C", 5000),
    ("pulse", "Unstable Sith Lightsaber", "The crystal is cracked.", "FFB0A0 FF5040 FFC0B0 FF4030", "FF1000 900000 FF2000 700000", 1100),
    ("plague", "Plaguefire Lightsaber", "", None, "60FF00 D0FF00 00C040 D0FF00", 4000),
]
