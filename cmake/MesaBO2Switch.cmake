# MesaBO2Switch.cmake — target impor MesaBO2::Vulkan untuk port Switch (devkitA64).
#
#   set(MESA_SDK /jalur/ke/sdk/portlibs)   # atau env MESA_SDK, keluaran tools/fetch-sdk.sh
#   include(cmake/MesaBO2Switch.cmake)
#   target_link_libraries(game PRIVATE MesaBO2::Vulkan)
#
# Menyediakan: header Vulkan SDK, libvulkan.a statis (NVK), zstd, rantai tautan berulang, stub libelf,
# dan -Wl,-u,vkGetInstanceProcAddr agar entrypoint publik ikut tertaut. Belum diuji lintas port.
if(TARGET MesaBO2::Vulkan)
    return()
endif()
if(NOT DEFINED MESA_SDK AND DEFINED ENV{MESA_SDK})
    set(MESA_SDK "$ENV{MESA_SDK}")
endif()
if(NOT MESA_SDK OR NOT EXISTS "${MESA_SDK}/lib/libvulkan.a")
    message(FATAL_ERROR "MESA_SDK harus menunjuk folder portlibs yang berisi lib/libvulkan.a (jalankan tools/fetch-sdk.sh)")
endif()
if(NOT DEFINED DEVKITPRO)
    set(DEVKITPRO "$ENV{DEVKITPRO}")
endif()
foreach(_a "${MESA_SDK}/lib/libzstd.a" "${DEVKITPRO}/portlibs/switch/lib/libexpat.a"
           "${DEVKITPRO}/portlibs/switch/lib/libz.a" "${DEVKITPRO}/libnx/lib/libnx.a")
    if(NOT EXISTS "${_a}")
        message(FATAL_ERROR "Arsip diperlukan tidak ada: ${_a} (pacman: switch-zlib switch-libexpat)")
    endif()
endforeach()

get_filename_component(_mesabo2_root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
enable_language(C)
add_library(mesabo2_vulkan INTERFACE)
add_library(MesaBO2::Vulkan ALIAS mesabo2_vulkan)
target_sources(mesabo2_vulkan INTERFACE "${_mesabo2_root}/src/elf_stubs.c" "${_mesabo2_root}/src/mesabo2.c")
target_include_directories(mesabo2_vulkan INTERFACE "${MESA_SDK}/include" "${_mesabo2_root}/include")
set(_chain
    "${MESA_SDK}/lib/libvulkan.a" "${DEVKITPRO}/portlibs/switch/lib/libexpat.a"
    "${MESA_SDK}/lib/libzstd.a" "${DEVKITPRO}/portlibs/switch/lib/libz.a" "${DEVKITPRO}/libnx/lib/libnx.a")
# rantai diulang dua kali supaya referensi silang antar arsip terselesaikan tanpa --start-group
target_link_libraries(mesabo2_vulkan INTERFACE ${_chain} ${_chain} stdc++ m)
target_link_options(mesabo2_vulkan INTERFACE -pthread -Wl,-z,notext -Wl,-u,vkGetInstanceProcAddr)
target_compile_definitions(mesabo2_vulkan INTERFACE VK_NO_PROTOTYPES)
