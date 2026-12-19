# loginwindow's panel to PNG (run on NextBSD, after building
# ../../apps-loginwindow there).
include $(GNUSTEP_MAKEFILES)/common.make
APP_NAME = LWSnap
L = ../../src/apps-loginwindow
LWSnap_OBJC_FILES = snap.m
LWSnap_INCLUDE_DIRS = -I$(L)/Source -I/usr/local/include
LWSnap_OBJ_FILES = $(L)/obj/loginwindow.obj/Source/LWLoginView.m.o
LWSnap_RESOURCE_FILES = $(L)/Resources/Cube.png $(L)/Resources/Fonts
LWSnap_LANGUAGES = English Japanese
LWSnap_LOCALIZED_RESOURCE_FILES = Localizable.strings
ADDITIONAL_OBJCFLAGS = -w
LWSnap_GUI_LIBS += -L/usr/local/lib -lfontconfig
include $(GNUSTEP_MAKEFILES)/application.make
before-all::
	mkdir -p English.lproj Japanese.lproj
	cp $(L)/English.lproj/Localizable.strings English.lproj/
	cp $(L)/Japanese.lproj/Localizable.strings Japanese.lproj/
