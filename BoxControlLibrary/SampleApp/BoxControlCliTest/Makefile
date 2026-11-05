CXX := clang++
DEPLOYMENT_FLAGS := -arch arm64 -arch x86_64 -mmacosx-version-min=12.3
CXXFLAGS := -std=c++11 -Wall -Wextra -Werror $(DEPLOYMENT_FLAGS) -I../../Sources/BoxControlLibrary/include
LDFLAGS := -Lbuild -lBoxControlLibrary -Wl,-rpath,@executable_path

LIBRARY_ROOT := ../../Sources/BoxControlLibrary
LIBRARY_SOURCES := $(LIBRARY_ROOT)/BoxControlLibrary.cpp $(LIBRARY_ROOT)/BoxCore.cpp $(LIBRARY_ROOT)/SerialCommand.cpp
LIBRARY_HEADERS := $(LIBRARY_ROOT)/include/BoxControlLibrary.h $(LIBRARY_ROOT)/include/BoxControlLibraryC.h $(LIBRARY_ROOT)/BoxCore.h $(LIBRARY_ROOT)/SerialCommand.h

APP := build/BoxControlCliTest
DYLIB := build/libBoxControlLibrary.dylib

.PHONY: all run clean

all: $(APP)

$(APP): main.cpp $(DYLIB)
	$(CXX) $(CXXFLAGS) main.cpp $(LDFLAGS) -o $(APP)

$(DYLIB): $(LIBRARY_SOURCES) $(LIBRARY_HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) -DBOXCONTROL_LIBRARY_BUILD -fvisibility=hidden -dynamiclib \
		-Wl,-install_name,@rpath/libBoxControlLibrary.dylib $(LIBRARY_SOURCES) -o $(DYLIB)

run: all
	$(APP)

clean:
	rm -rf build
