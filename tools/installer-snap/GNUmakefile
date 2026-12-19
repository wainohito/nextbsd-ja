# Installer.app's screens to PNG (run on NextBSD, after building
# ../../apps-installer there): its objects but main, its localized
# resources, this main.
include $(GNUSTEP_MAKEFILES)/common.make
APP_NAME = InstallerSnap
I = ../../apps-installer
InstallerSnap_OBJC_FILES = snap.m
InstallerSnap_INCLUDE_DIRS = -I$(I)
InstallerSnap_OBJ_FILES = $(I)/obj/Installer.obj/ISController.m.o $(I)/obj/Installer.obj/ISDisks.m.o \
	$(I)/obj/Installer.obj/ISViews.m.o $(wildcard $(I)/Frameworks/NBSettings/obj/NBSettings.obj/*.o) \
	$(I)/Frameworks/NBSettings/obj/system/NBHelperClient.o $(I)/Frameworks/NBSettings/obj/system/settingshelperUser.o
InstallerSnap_LANGUAGES = English Japanese
InstallerSnap_LOCALIZED_RESOURCE_FILES = Localizable.strings
ADDITIONAL_OBJCFLAGS = -w
ADDITIONAL_LDFLAGS += -L/usr/lib/system -Wl,-rpath,/usr/lib/system
InstallerSnap_GUI_LIBS += -llaunch -lsystem_kernel
include $(GNUSTEP_MAKEFILES)/application.make
