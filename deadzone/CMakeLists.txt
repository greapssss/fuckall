cmake_minimum_required(VERSION 3.20)
cmake_policy(SET CMP0091 NEW)
project(DEADZONE LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
option(DEADZONE_NOCRT "Build the isolated MSVC no-CRT diagnostic candidate" OFF)
option(DEADZONE_NOCRT_LTCG "Build no-CRT game code with LTCG and a separate /GL- runtime helper object" OFF)
# Only the renderer is needed to run; the DZP decoder is kept in the tree but not linked
# until the level loader actually uses it (saves bytes).
set(DEADZONE_SOURCE "main.cpp" CACHE FILEPATH "Source file used for the DEADZONE executable")
add_executable(DEADZONE WIN32 ${DEADZONE_SOURCE})
target_link_libraries(DEADZONE PRIVATE kernel32 opengl32 user32 gdi32)
if(MSVC)
  # Favor size and let the linker discard unused functions and global data.
  target_compile_options(DEADZONE PRIVATE /W4 /O1 /Gy /Gw /GF /Zc:inline)
  target_link_options(DEADZONE PRIVATE /OPT:REF /OPT:ICF /INCREMENTAL:NO "/MAP:${CMAKE_CURRENT_BINARY_DIR}/DEADZONE.map")
  if(DEADZONE_NOCRT)
    set_property(TARGET DEADZONE PROPERTY MSVC_RUNTIME_LIBRARY "")
    target_compile_options(DEADZONE PRIVATE /GR- /EHs-c- /GS- /Zl /Zc:threadSafeInit-)
    target_link_options(DEADZONE PRIVATE
      /NODEFAULTLIB
      /NODEFAULTLIB:libcmt
      /NODEFAULTLIB:libvcruntime
      /NODEFAULTLIB:libucrt
      /NODEFAULTLIB:oldnames
      /NODEFAULTLIB:msvcrt
      /NODEFAULTLIB:ucrt
      /ENTRY:DZEntry
      /SUBSYSTEM:WINDOWS
      /Brepro
    )
    if(DEADZONE_NOCRT_LTCG)
      target_compile_options(DEADZONE PRIVATE /GL)
      target_link_options(DEADZONE PRIVATE /LTCG)
      target_sources(DEADZONE PRIVATE dz_nocrt_runtime.cpp)
      set_source_files_properties(dz_nocrt_runtime.cpp PROPERTIES COMPILE_OPTIONS "/GL-")
    else()
      # MSVC rejects user-defined memory helper bodies inside a /GL object.
      target_compile_options(DEADZONE PRIVATE /GL-)
    endif()
  else()
    target_compile_options(DEADZONE PRIVATE /GL)
    target_link_options(DEADZONE PRIVATE /LTCG)
  endif()
else()
  # Fixed-capacity arrays keep the renderer independent of the C++ heap/container runtime.
  target_compile_options(DEADZONE PRIVATE -Wall -Wextra -Os -flto -ffunction-sections -fdata-sections -fno-exceptions -fno-rtti -fno-unwind-tables -fno-asynchronous-unwind-tables -fno-ident)
  target_link_options(DEADZONE PRIVATE -static -s -flto -Wl,--gc-sections -Wl,--build-id=none)
endif()
