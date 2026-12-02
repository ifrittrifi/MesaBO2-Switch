# mesabo2.mk — untuk Makefile devkitPro. Sertakan SETELAH deklarasi SOURCES/INCLUDES/LIBS/CFLAGS.
#   MESA_SDK := /jalur/portlibs      (keluaran tools/fetch-sdk.sh)
#   include /jalur/MesaBO2-Switch/mk/mesabo2.mk
# Menambah: include, sumber runtime, rantai tautan berulang dua kali. Belum diuji.
MESABO2_ROOT := $(patsubst %/,%,$(dir $(lastword $(MAKEFILE_LIST))))/..
ifeq ($(MESA_SDK),)
$(error MESA_SDK belum diatur; jalankan tools/fetch-sdk.sh)
endif
MESABO2_SRC := $(MESABO2_ROOT)/src/mesabo2.cpp $(MESABO2_ROOT)/src/guard.cpp $(MESABO2_ROOT)/src/elf_stubs.c
MESABO2_CFLAGS := -I$(MESA_SDK)/include -I$(MESABO2_ROOT)/include -DVK_NO_PROTOTYPES
MESABO2_CHAIN := $(MESA_SDK)/lib/libvulkan.a $(DEVKITPRO)/portlibs/switch/lib/libexpat.a $(MESA_SDK)/lib/libzstd.a \
                 $(DEVKITPRO)/portlibs/switch/lib/libz.a $(DEVKITPRO)/libnx/lib/libnx.a
MESABO2_LDFLAGS := $(MESABO2_CHAIN) $(MESABO2_CHAIN) -lstdc++ -lm -pthread -Wl,-z,notext -Wl,-u,vkGetInstanceProcAddr
CFLAGS += $(MESABO2_CFLAGS)
CXXFLAGS += $(MESABO2_CFLAGS)
LDFLAGS += $(MESABO2_LDFLAGS)
