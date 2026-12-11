# Passed to SDL3's own configure as CMAKE_PROJECT_SDL3_INCLUDE: builds an SDL3.dll for
# Windows 95 to 2000, which lack functions the ordinary one imports (docs/windows.md).
if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4 OR NOT CMAKE_C_COMPILER_ID STREQUAL "GNU")
    message(FATAL_ERROR "SDL3 for Windows 95 to 2000 needs a 32-bit MinGW GCC")
endif()

# What the game does not need there, or what these systems lack
foreach(feature CAMERA DIALOG GPU HAPTIC HIDAPI JOYSTICK OPENGL OPENGLES RENDER_D3D RENDER_D3D11
        RENDER_D3D12 RENDER_GPU SENSOR STATIC TEST_LIBRARY TRAY VULKAN WASAPI)
    set(SDL_${feature} OFF CACHE BOOL "" FORCE)
endforeach()
set(HAVE_MMDEVICEAPI_H 0 CACHE INTERNAL "")
# NT 4 and Windows 95 do not save the SSE registers when they switch threads
foreach(feature SSE SSE2 SSE3 SSE4_1 SSE4_2 AVX AVX2 AVX512F)
    set(SDL_${feature} OFF CACHE BOOL "" FORCE)
endforeach()
# Their msvcrt.dll has no _strtoi64 and _strtoui64, SDL its own
set(LIBC_HAS_STRTOLL 0 CACHE INTERNAL "")
set(LIBC_HAS_STRTOULL 0 CACHE INTERNAL "")

# Windows 95 lacks InitializeCriticalSectionAndSpinCount and TryEnterCriticalSection, which SDL's
# Windows mutexes need: the generic ones take their place
function(s4r_old_windows)
    set(ours "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
    set(src "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_sources(SDL3-shared PRIVATE
        "${ours}/sdl-win2000.c"
        "${ours}/sdl-nt4.c"
        "${ours}/sdl-win9x.c"
        "${ours}/sdl-dsound-legacy.c"
        "${ours}/sdl-condition-legacy.c"
        "${ours}/sdl-delay-legacy.c"
        "${src}/thread/generic/SDL_sysmutex.c")
    set_source_files_properties("${src}/thread/windows/SDL_sysmutex.c" "${src}/thread/windows/SDL_syscond_cv.c"
        PROPERTIES HEADER_FILE_ONLY TRUE)
    set_source_files_properties("${src}/audio/directsound/SDL_directsound.c"
        PROPERTIES COMPILE_OPTIONS "-include;${ours}/sdl-dsound-legacy.h")
    set_source_files_properties("${src}/thread/windows/SDL_syssem.c"
        PROPERTIES COMPILE_OPTIONS "-include;${ours}/sdl-semaphore-legacy.h")
    set_source_files_properties("${src}/timer/windows/SDL_systimer.c"
        PROPERTIES COMPILE_OPTIONS "-include;${ours}/sdl-delay-legacy.h")
endfunction()
cmake_language(DEFER CALL s4r_old_windows)
