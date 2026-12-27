# Pack icons for the launcher, into TheSims2.app/Contents/Resources/packs, from SRC (resources/pack-icons)
# as <pack id>.png (EP1.png, SP8.png). Without them the launcher uses the copy's own icons.
# Usage: cmake -DSRC=<folder> -DDST=<Resources/packs> -P bundle_pack_art.cmake (runs on every build).
file(REMOVE_RECURSE "${DST}")
file(GLOB _icons "${SRC}/EP[0-9].png" "${SRC}/SP[0-9].png")
if(_icons)
    file(COPY ${_icons} DESTINATION "${DST}")
    list(LENGTH _icons _count)
    message(STATUS "Pack icons: ${_count} from ${SRC}")
else()
    message(STATUS "Pack icons: none in ${SRC}, the launcher uses the copy's own")
endif()
