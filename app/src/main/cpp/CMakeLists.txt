cmake_minimum_required(VERSION 3.18)
project(truco C)
set(CMAKE_C_STANDARD 11)

# --- raylib (baixada do GitHub na primeira compilação; precisa de internet) ---
set(PLATFORM "Android" CACHE STRING "" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
include(FetchContent)
FetchContent_Declare(raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 5.5
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(raylib)

# --- o jogo: libtruco.so (o nome tem que ser igual ao android.app.lib_name do AndroidManifest.xml) ---
set(GLUE ${CMAKE_ANDROID_NDK}/sources/android/native_app_glue)
add_library(truco SHARED jogo/main.c ${GLUE}/android_native_app_glue.c)
target_include_directories(truco PRIVATE ${GLUE} jogo)
target_compile_definitions(truco PRIVATE PLATFORM_ANDROID)
target_compile_options(truco PRIVATE -Wno-unused-function -Wno-unused-variable)
target_link_libraries(truco raylib log android EGL GLESv2 OpenSLES m)
set_target_properties(truco PROPERTIES LINK_FLAGS "-u ANativeActivity_onCreate")
