cmake_minimum_required(VERSION 3.20)
project(PsdAiThumbnailProvider LANGUAGES CXX)

if(NOT WIN32)
  message(FATAL_ERROR "This project must be built on Windows.")
endif()

# Static CRT: the DLL needs no Visual C++ redistributable on the user's PC.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_library(PsdAiThumbnailProvider SHARED
  src/dllmain.cpp
  src/thumbnail_provider.cpp
  src/psd_preview.cpp
  src/psd_composite.cpp
  src/pdf_render.cpp
  src/wic_bitmap.cpp
  src/provider.def
)

target_compile_features(PsdAiThumbnailProvider PRIVATE cxx_std_17)
target_compile_definitions(PsdAiThumbnailProvider PRIVATE
  UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
)
if(MSVC)
  target_compile_options(PsdAiThumbnailProvider PRIVATE /permissive- /EHsc /utf-8 /W3)
endif()
target_link_libraries(PsdAiThumbnailProvider PRIVATE
  windowscodecs shlwapi ole32 shell32 shcore advapi32 windowsapp
)
set_target_properties(PsdAiThumbnailProvider PROPERTIES
  OUTPUT_NAME "PsdAiThumbnailProvider"
)
