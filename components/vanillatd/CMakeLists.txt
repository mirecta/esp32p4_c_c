

cmake_minimum_required(VERSION 3.16)

# Path to the sibling vanilla-conquer repo.
# Override with -DVANILLA_CONQUER_DIR=/your/path if needed.
if(NOT DEFINED VANILLA_CONQUER_DIR)
    get_filename_component(VANILLA_CONQUER_DIR
        "${CMAKE_CURRENT_SOURCE_DIR}/../../../vanilla-conquer" ABSOLUTE)
endif()

set(VC_COM "${VANILLA_CONQUER_DIR}/common")
set(VC_TD  "${VANILLA_CONQUER_DIR}/tiberiandawn")

# ---------------------------------------------------------------------------
# Common library sources (mirrors upstream COMMON_SRC, ESP32 paths substituted)
# ---------------------------------------------------------------------------
set(COMMON_SRC
    # gitinfo.cpp is generated upstream; we provide a static stub
    "${CMAKE_CURRENT_SOURCE_DIR}/gitinfo.cpp"

    ${VC_COM}/_diptabl.cpp
    ${VC_COM}/alloc.cpp
    ${VC_COM}/auduncmp.cpp
    ${VC_COM}/b64pipe.cpp
    ${VC_COM}/b64straw.cpp
    ${VC_COM}/base64.cpp
    ${VC_COM}/bfiofile.cpp
    ${VC_COM}/blowfish.cpp
    ${VC_COM}/blowpipe.cpp
    ${VC_COM}/blwstraw.cpp
    ${VC_COM}/buff.cpp
    ${VC_COM}/buffer.cpp
    ${VC_COM}/buffglbl.cpp
    ${VC_COM}/ccfile.cpp
    ${VC_COM}/cdfile.cpp
    ${VC_COM}/cliprect.cpp
    ${VC_COM}/combuf.cpp
    ${VC_COM}/control.cpp
    ${VC_COM}/crc.cpp
    ${VC_COM}/crew.cpp
    ${VC_COM}/cstraw.cpp
    ${VC_COM}/debugstring.cpp
    ${VC_COM}/delay.cpp
    ${VC_COM}/dipthong.cpp
    ${VC_COM}/drawbuff.cpp
    ${VC_COM}/drawline.cpp
    ${VC_COM}/drawmisc.cpp
    ${VC_COM}/face.cpp
    ${VC_COM}/fading.cpp
    ${VC_COM}/field.cpp
    ${VC_COM}/file.cpp
    ${VC_COM}/filepcx.cpp
    ${VC_COM}/fixed.cpp
    ${VC_COM}/font.cpp
    ${VC_COM}/gadget.cpp
    ${VC_COM}/getshape.cpp
    ${VC_COM}/graphicsviewport.cpp
    ${VC_COM}/hsv.cpp
    ${VC_COM}/iff.cpp
    ${VC_COM}/ini.cpp
    ${VC_COM}/int.cpp
    ${VC_COM}/internet.cpp
    ${VC_COM}/irandom.cpp
    ${VC_COM}/keybuff.cpp
    ${VC_COM}/keyframe.cpp
    ${VC_COM}/lcw.cpp
    ${VC_COM}/lcwpipe.cpp
    ${VC_COM}/lcwstraw.cpp
    ${VC_COM}/linear.cpp
    ${VC_COM}/link.cpp
    ${VC_COM}/load.cpp
    ${VC_COM}/memrev.cpp
    ${VC_COM}/misc.cpp
    ${VC_COM}/mixfile.cpp
    ${VC_COM}/mp.cpp
    ${VC_COM}/newdel.cpp
    ${VC_COM}/packet.cpp
    ${VC_COM}/palette.cpp
    ${VC_COM}/palettec.cpp
    ${VC_COM}/paths.cpp
    ${VC_COM}/pipe.cpp
    ${VC_COM}/pk.cpp
    ${VC_COM}/pkpipe.cpp
    ${VC_COM}/pkstraw.cpp
    ${VC_COM}/ramfile.cpp
    ${VC_COM}/random.cpp
    ${VC_COM}/rawfile.cpp
    ${VC_COM}/readline.cpp
    ${VC_COM}/rect.cpp
    ${VC_COM}/rgb.cpp
    ${VC_COM}/rndstraw.cpp
    ${VC_COM}/settings.cpp
    ${VC_COM}/sha.cpp
    ${VC_COM}/shape.cpp
    ${VC_COM}/shapipe.cpp
    ${VC_COM}/shastraw.cpp
    ${VC_COM}/soscodec.cpp
    ${VC_COM}/stamp.cpp
    ${VC_COM}/straw.cpp
    ${VC_COM}/timer.cpp
    ${VC_COM}/timerdwn.cpp
    ${VC_COM}/tobuff.cpp
    ${VC_COM}/toggle.cpp
    ${VC_COM}/vector.cpp
    ${VC_COM}/winasm.cpp
    ${VC_COM}/windows.cpp
    ${VC_COM}/winhide.cpp
    ${VC_COM}/winstub.cpp
    ${VC_COM}/wsa.cpp
    ${VC_COM}/xordelta.cpp
    ${VC_COM}/xpipe.cpp
    ${VC_COM}/xstraw.cpp

    # Platform-specific: POSIX file I/O (newlib on ESP-IDF has everything needed)
    ${VC_COM}/file_posix.cpp

    # COMMONV sources: VQA, framebuffer, keyboard base
    ${VC_COM}/framelimit.cpp
    ${VC_COM}/gbuffer.cpp
    ${VC_COM}/interpal.cpp
    ${VC_COM}/unvqbuff.cpp
    ${VC_COM}/vqaconfig.cpp
    ${VC_COM}/vqadrawer.cpp
    ${VC_COM}/vqaloader.cpp
    ${VC_COM}/vqapalette.cpp
    ${VC_COM}/vqatask.cpp
    ${VC_COM}/vqaaudio_null.cpp
    ${VC_COM}/vqaver.cpp
    ${VC_COM}/wwkeyboard.cpp
    ${VC_COM}/wwmouse.cpp
)

# ---------------------------------------------------------------------------
# Tiberian Dawn game sources
# ---------------------------------------------------------------------------
set(TIBDAWN_SRC
    ${VC_TD}/aadata.cpp
    ${VC_TD}/abstract.cpp
    ${VC_TD}/adata.cpp
    ${VC_TD}/aircraft.cpp
    ${VC_TD}/anim.cpp
    ${VC_TD}/audio.cpp
    ${VC_TD}/base.cpp
    ${VC_TD}/bbdata.cpp
    ${VC_TD}/bdata.cpp
    ${VC_TD}/building.cpp
    ${VC_TD}/bullet.cpp
    ${VC_TD}/cargo.cpp
    ${VC_TD}/ccini.cpp
    ${VC_TD}/cdata.cpp
    ${VC_TD}/cell.cpp
    ${VC_TD}/checkbox.cpp
    ${VC_TD}/cheklist.cpp
    ${VC_TD}/colrlist.cpp
    ${VC_TD}/combat.cpp
    ${VC_TD}/confdlg.cpp
    ${VC_TD}/conquer.cpp
    ${VC_TD}/const.cpp
    ${VC_TD}/coord.cpp
    ${VC_TD}/credits.cpp
    ${VC_TD}/debug.cpp
    ${VC_TD}/dial8.cpp
    ${VC_TD}/dialog.cpp
    ${VC_TD}/display.cpp
    ${VC_TD}/door.cpp
    ${VC_TD}/drive.cpp
    ${VC_TD}/drop.cpp
    ${VC_TD}/edit.cpp
    ${VC_TD}/ending.cpp
    ${VC_TD}/event.cpp
    ${VC_TD}/expand.cpp
    ${VC_TD}/facing.cpp
    ${VC_TD}/factory.cpp
    ${VC_TD}/findpath.cpp
    ${VC_TD}/flasher.cpp
    ${VC_TD}/fly.cpp
    ${VC_TD}/foot.cpp
    ${VC_TD}/fuse.cpp
    ${VC_TD}/gamedlg.cpp
    ${VC_TD}/gauge.cpp
    ${VC_TD}/globals.cpp
    ${VC_TD}/goptions.cpp
    ${VC_TD}/gscreen.cpp
    ${VC_TD}/hdata.cpp
    ${VC_TD}/heap.cpp
    ${VC_TD}/help.cpp
    ${VC_TD}/house.cpp
    ${VC_TD}/iconset.cpp
    ${VC_TD}/idata.cpp
    ${VC_TD}/infantry.cpp
    ${VC_TD}/init.cpp
    ${VC_TD}/intro.cpp
    ${VC_TD}/iomap.cpp
    ${VC_TD}/ioobj.cpp
    ${VC_TD}/jshell.cpp
    ${VC_TD}/layer.cpp
    ${VC_TD}/lib.cpp
    ${VC_TD}/list.cpp
    ${VC_TD}/loaddlg.cpp
    ${VC_TD}/logic.cpp
    ${VC_TD}/map.cpp
    ${VC_TD}/mapeddlg.cpp
    ${VC_TD}/mapedit.cpp
    ${VC_TD}/mapedplc.cpp
    ${VC_TD}/mapedsel.cpp
    ${VC_TD}/mapedtm.cpp
    ${VC_TD}/mapsel.cpp
    ${VC_TD}/menus.cpp
    ${VC_TD}/miscasm.cpp
    ${VC_TD}/mission.cpp
    ${VC_TD}/monoc.cpp
    ${VC_TD}/mouse.cpp
    ${VC_TD}/mplayer.cpp
    ${VC_TD}/msgbox.cpp
    ${VC_TD}/msglist.cpp
    ${VC_TD}/nulldlg.cpp
    ${VC_TD}/object.cpp
    ${VC_TD}/odata.cpp
    ${VC_TD}/options.cpp
    ${VC_TD}/overlay.cpp
    ${VC_TD}/power.cpp
    ${VC_TD}/profile.cpp
    ${VC_TD}/queue.cpp
    ${VC_TD}/radar.cpp
    ${VC_TD}/radio.cpp
    ${VC_TD}/reinf.cpp
    ${VC_TD}/rules.cpp
    ${VC_TD}/saveload.cpp
    ${VC_TD}/scenario.cpp
    ${VC_TD}/scenarioini.cpp
    ${VC_TD}/score.cpp
    ${VC_TD}/scroll.cpp
    ${VC_TD}/sdata.cpp
    ${VC_TD}/shapebtn.cpp
    ${VC_TD}/sidebar.cpp
    ${VC_TD}/slider.cpp
    ${VC_TD}/smudge.cpp
    ${VC_TD}/sounddlg.cpp
    ${VC_TD}/special.cpp
    ${VC_TD}/startup.cpp
    ${VC_TD}/stats.cpp
    ${VC_TD}/super.cpp
    ${VC_TD}/tab.cpp
    ${VC_TD}/tarcom.cpp
    ${VC_TD}/target.cpp
    ${VC_TD}/tdata.cpp
    ${VC_TD}/team.cpp
    ${VC_TD}/teamtype.cpp
    ${VC_TD}/techno.cpp
    ${VC_TD}/template.cpp
    ${VC_TD}/terrain.cpp
    ${VC_TD}/textbtn.cpp
    ${VC_TD}/theme.cpp
    ${VC_TD}/trigger.cpp
    ${VC_TD}/turret.cpp
    ${VC_TD}/txtlabel.cpp
    ${VC_TD}/udata.cpp
    ${VC_TD}/unit.cpp
    ${VC_TD}/visudlg.cpp
    ${VC_TD}/winstub.cpp
)

# ---------------------------------------------------------------------------
# ESP32-P4 HAL shims (local to this component)
# ---------------------------------------------------------------------------
set(ESP32_SRC
    video_esp32.cpp
    ppa_render.cpp
    soundio_esp32.cpp
    wwkeyboard_esp32.cpp
    ble_mouse_esp32.cpp
    paths_esp32.cpp
    sdcard_esp32.cpp
    vanillatd_entry.cpp
)

# ---------------------------------------------------------------------------
idf_component_register(
    SRCS
        ${COMMON_SRC}
        ${TIBDAWN_SRC}
        ${ESP32_SRC}
    INCLUDE_DIRS
        "${VANILLA_CONQUER_DIR}"
        "${VC_COM}"
        "${VC_TD}"
        "."
    REQUIRES
        fatfs
        sdmmc
        vfs
        driver
        esp_driver_gpio
        esp_driver_ppa
        esp_driver_spi
        esp_mm
        nvs_flash
        bt
)

# Rename main() in startup.cpp so it can be called from Rust as vanillatd_main()
set_source_files_properties("${VC_TD}/startup.cpp"
    PROPERTIES COMPILE_FLAGS "-Dmain=__cnc_main__")

# NimBLE headers needed by ble_mouse_esp32.cpp.
# REQUIRES bt adds them via cmake propagation but the generated embuild setup
# doesn't always propagate them, so we pull the bt component path explicitly.
idf_component_get_property(bt_dir bt COMPONENT_DIR)
target_include_directories(${COMPONENT_LIB} PRIVATE
    "${bt_dir}/host/nimble/nimble/porting/nimble/include"
    "${bt_dir}/host/nimble/nimble/nimble/include"
    "${bt_dir}/host/nimble/nimble/nimble/host/include"
    "${bt_dir}/host/nimble/nimble/nimble/host/util/include"
    "${bt_dir}/host/nimble/port/include"
    "${bt_dir}/host/nimble/nimble/nimble/transport/include"
    "${bt_dir}/host/nimble/esp-hci/include"
    "${bt_dir}/host/nimble/nimble/porting/npl/freertos/include"
)

# Suppress upstream warnings-as-errors and known benign warnings
target_compile_options(${COMPONENT_LIB} PRIVATE
    # Force-include shim to fix FreeRTOS/game LIST_H guard collision (see file for details)
    -include "${CMAKE_CURRENT_SOURCE_DIR}/esp32_preinclude.h"
    # Original C&C code casts table bytes to (char) expecting signed values (x86 default).
    # Xtensa uses unsigned char by default, which inverts movement for directions > DIR_E.
    -fsigned-char
    -Wno-error
    -Wno-narrowing
    -Wno-unused-parameter
    -Wno-unused-variable
    -Wno-sign-compare
    -Wno-format
    -fpermissive
    -std=c++14
)

target_compile_definitions(${COMPONENT_LIB} PRIVATE
    ESP32P4_BUILD
    NEW_VIDEO_BUILD
    MEGAMAPS
    NONETWORK
    # Prevent the game's C-era bool/true/false typedefs from clashing with C++ keywords
    TRUE_FALSE_DEFINED
)
