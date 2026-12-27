set(data best.dat gray_ship.bmp ENE2.bmp explode.bmp desert.bmp bfire.wav bangbang.wav lboom.wav p_bang.wav bounce.wav shield.wav level.wav)
list(TRANSFORM data PREPEND upstream/)
kit_add_game(duel SOURCES upstream/duel.cpp upstream/gameproc.cpp upstream/util.cpp RC upstream/resource.rc FILES ${data}
    DEFINES UNICODE _UNICODE)
