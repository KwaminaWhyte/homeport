kit_add_game(skifree SOURCES upstream/skifree_decomp.c IMAGE ski32.exe)

# The same game from its original .exe, with no source: see convert/.
kit_convert_game(skifree-exe ski32.exe)
