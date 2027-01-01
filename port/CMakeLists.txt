cmake_minimum_required(VERSION 3.16)
project(th01_psp CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

file(GLOB GAME_SOURCES CONFIGURE_DEPENDS src/game/*.cpp)
add_executable(th01_psp 
	src/assets.cpp src/audio.cpp src/clip.cpp src/data_file.cpp src/ending.cpp
	src/gu_text.cpp src/hud.cpp src/input.cpp src/main.cpp src/mixer.cpp
	src/paint.cpp src/save.cpp src/stage_view.cpp src/title.cpp ${GAME_SOURCES}
)
target_compile_options(th01_psp PRIVATE -Wall -Wextra -Wdouble-promotion -O2 -fno-exceptions -fno-rtti)
set(SCRIPTED_INPUT 0 CACHE STRING "Test builds that play by themselves: 1 or 2")
if(SCRIPTED_INPUT)
	target_compile_definitions(th01_psp PRIVATE SCRIPTED_INPUT=${SCRIPTED_INPUT})
endif()
set(START_STAGE "" CACHE STRING "Test builds: starting stage index (0-19)")
if(NOT "${START_STAGE}" STREQUAL "")
	target_compile_definitions(th01_psp PRIVATE START_STAGE=${START_STAGE})
endif()
set(START_ROUTE "" CACHE STRING "Test builds: starting route (0=NONE, 1=MAKAI, 2=JIGOKU)")
if(NOT "${START_ROUTE}" STREQUAL "")
	target_compile_definitions(th01_psp PRIVATE START_ROUTE=${START_ROUTE})
endif()
set(ENDING_TEST 0 CACHE STRING "Test builds: jump straight to Jigoku ending (1=good, 2=bad)")
if(ENDING_TEST)
	target_compile_definitions(th01_psp PRIVATE ENDING_TEST=${ENDING_TEST})
endif()
target_link_libraries(th01_psp PRIVATE
	pspaudio pspdebug pspgu pspge pspdisplay pspctrl psppower psprtc
)

# The port's own textures.
set(ASSETS ${CMAKE_SOURCE_DIR}/assets)
file(GLOB ASSET_FILES CONFIGURE_DEPENDS ${ASSETS}/*.bin)
target_compile_definitions(th01_psp PRIVATE ASSETS_DIR="${ASSETS}")

# The icon, background and music are ZUN's and Amusement Makers' work, so they are
# not part of the repository. See make_art.py, make_music.py and
# make_icon_video.py in tools/art.
set(ART ${CMAKE_SOURCE_DIR}/art)
set(ICON NULL)
set(BACKGROUND NULL)
set(MUSIC NULL)
set(MOVING_ICON NULL)
if(EXISTS ${ART}/ICON0.PNG AND EXISTS ${ART}/PIC1.PNG)
	set(ICON ${ART}/ICON0.PNG)
	set(BACKGROUND ${ART}/PIC1.PNG)
endif()
if(EXISTS ${ART}/SND0.AT3)
	set(MUSIC ${ART}/SND0.AT3)
endif()
if(EXISTS ${ART}/ICON1.PMF)
	set(MOVING_ICON ${ART}/ICON1.PMF)
endif()
set_source_files_properties(src/assets.cpp PROPERTIES OBJECT_DEPENDS "${ASSET_FILES}")

# Packs the program again when only the art changed.
file(GLOB ART_FILES CONFIGURE_DEPENDS ${ART}/*.PNG ${ART}/*.AT3 ${ART}/*.PMF)
set_property(TARGET th01_psp APPEND PROPERTY LINK_DEPENDS "${ART_FILES}")

create_pbp_file(
	TARGET th01_psp
	ICON_PATH ${ICON}
	ANIM_PATH ${MOVING_ICON}
	BACKGROUND_PATH ${BACKGROUND}
	PREVIEW_PATH NULL
	MUSIC_PATH ${MUSIC}
	TITLE "Touhou 1: Highly Responsive to Prayers"
)
