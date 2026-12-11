cmake_minimum_required(VERSION 3.20)
project(DEADZONE LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Only the renderer is needed to run; the DZP decoder is kept in the tree but not linked
# until the level loader actually uses it (saves bytes).
add_executable(DEADZONE WIN32 main.cpp)
target_link_libraries(DEADZONE PRIVATE opengl32 user32 gdi32)
if(MSVC)
  # Favor size and let the linker discard unused functions and global data.
  target_compile_options(DEADZONE PRIVATE /W4 /O1 /GL /Gy /Gw /GF /Zc:inline)
  # Isolated experiment: disable C++ exception unwinding only when explicitly requested.
  # The game source has no throw/try/catch; SEH and /GS stack-cookie checks remain enabled.
  if(DZ_NO_CPP_EXCEPTIONS)
    target_compile_options(DEADZONE PRIVATE /EHs- /EHc-)
  endif()
  target_link_options(DEADZONE PRIVATE /LTCG /OPT:REF /OPT:ICF /INCREMENTAL:NO "/MAP:${CMAKE_CURRENT_BINARY_DIR}/DEADZONE.map")
  if(DZ_LINK_DIAGNOSTICS)
    target_link_options(DEADZONE PRIVATE /VERBOSE:REF /VERBOSE:ICF)
  endif()
else()
  # Fixed-capacity arrays keep the renderer independent of the C++ heap/container runtime.
  target_compile_options(DEADZONE PRIVATE -Wall -Wextra -Os -flto -ffunction-sections -fdata-sections -fno-exceptions -fno-rtti -fno-unwind-tables -fno-asynchronous-unwind-tables -fno-ident)
  target_link_options(DEADZONE PRIVATE -static -s -flto -Wl,--gc-sections -Wl,--build-id=none)
endif()
