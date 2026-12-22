NH_QT_MAJOR ?= 5
NICKELHOOK := vendor/NickelHook/
include $(NICKELHOOK)NickelHook.mk

override LIBRARY := src/libnickelfix.so
override SOURCES += src/common/config.c src/common/compat/memory.cc src/common/covers/cache.cc src/common/covers/bridge.cc src/common/covers/epub.cc src/common/covers/clear.cc src/common/covers/menu.cc
override PKGCONF += Qt$(NH_QT_MAJOR)Widgets Qt$(NH_QT_MAJOR)Sql
override CPPFLAGS += -Isrc/common -DNTF_CONFIG_DIR='"/mnt/onboard/.adds/nickel-fix"' -DNTF_CONFIG_DIR_DISP='"KOBOeReader/.adds/nickel-fix"'
override CFLAGS += -Wall -Wextra -Werror -fvisibility=hidden
override CXXFLAGS += -Wall -Wextra -Werror -Wno-missing-field-initializers -fvisibility=hidden -fvisibility-inlines-hidden
ifeq ($(NH_QT_MAJOR),5)
override SOURCES += $(wildcard src/nickel-qt5/kepub-reader/*.cc) src/nickel-qt5/patches.cc src/nickel-qt5/sync/price_sync.cc src/nickel-qt5/sync/price_compat.cc src/nickel-qt5/connectivity/wifi_idle.cpp src/nickel-qt5/connectivity/usb_install.cc src/nickel-qt5/connectivity/bluetooth.cc src/nickel-qt5/connectivity/inline_idle.cc
override SOURCES += src/nickel-qt5/input/tap_idle.cc src/nickel-qt5/library/grid.cc
override MOCS += src/nickel-qt5/connectivity/wifi_idle.h
override PKGCONF += Qt5DBus
NTF_SYSROOT := $(shell $(CROSS_COMPILE)gcc -print-sysroot)
override CXXFLAGS += $(foreach module,QtCore QtGui QtWidgets QtDBus QtSql,-isystem $(NTF_SYSROOT)/usr/include/$(module))
NTF_QT_PRIVDIR := $(firstword $(wildcard $(NTF_SYSROOT)/usr/include/QtGui/*/QtGui/private))
NTF_QT_GUIPRIV := $(patsubst %/QtGui/private,%,$(NTF_QT_PRIVDIR))
NTF_QT_COREPRIV := $(subst /include/QtGui/,/include/QtCore/,$(NTF_QT_GUIPRIV))
override CXXFLAGS += -isystem $(NTF_QT_GUIPRIV) -isystem $(NTF_QT_GUIPRIV)/QtGui -isystem $(NTF_QT_COREPRIV) -isystem $(NTF_QT_COREPRIV)/QtCore
override KOBOROOT += src/nickelfix-usb:/usr/local/Kobo/nickelfix-usb res/nickelfix-device:/usr/local/Kobo/nickelfix-device
override GENERATED += src/nickelfix-usb
override KOBOROOT += res/uninstall:/mnt/onboard/.adds/nickel-fix/uninstall
# Retire the old plugin before Qt scans imageformats on the next boot.
override KOBOROOT += res/qt5-retired/typefix-library:/usr/local/Kobo/imageformats/libnickeltypefix.so
override KOBOROOT += res/qt5-retired/typefix-plugin-failsafe:/usr/local/Kobo/imageformats/libnickeltypefix.so.failsafe
override KOBOROOT += res/qt5-retired/typefix-root-failsafe:/usr/local/Kobo/libnickeltypefix.so.failsafe
else
override SOURCES += src/nickel-qt6/plugin.cc src/nickel-qt6/install.c $(NICKELHOOK)resources.c
override GENERATED += src/nickel-qt6/embedded_resources.h
PUBLIC_READER := src/nickel-qt6/reader
override SOURCES += $(PUBLIC_READER)/reader.cc $(PUBLIC_READER)/assets.cc $(PUBLIC_READER)/csm_preview.cc
endif
override SKIPCONFIGURE += strip
strip:
	$(STRIP) --strip-unneeded $(LIBRARY)
.PHONY: strip
include $(NICKELHOOK)NickelHook.mk
override CXXFLAGS += -std=gnu++$(if $(filter 6,$(NH_QT_MAJOR)),17,11)
# The Qt 5 SDK selects filesystem types before the first line of clear.cc.
src/common/covers/clear.o: private CPPFLAGS += -D_FILE_OFFSET_BITS=64
ifeq ($(NH_QT_MAJOR),6)
src/nickel-qt6/install.o: src/nickel-qt6/embedded_resources.h
src/nickel-qt6/embedded_resources.h: res/uninstall $(NICKELHOOK)embed_resources.py
	python3 $(NICKELHOOK)embed_resources.py $@ res/uninstall
endif

ifeq ($(NH_QT_MAJOR),5)
koboroot: src/nickelfix-usb
src/nickelfix-usb: src/nickel-qt5/connectivity/usb_main.cc src/nickel-qt5/connectivity/usb_handoff.h
	$(CXX) $(CXXFLAGS) -o $@ $<
	$(STRIP) --strip-unneeded $@
endif
