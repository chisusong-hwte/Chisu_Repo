CXX := clang++
CXXFLAGS := -std=c++11 -Wall -Wextra -Werror -I..
LDFLAGS := -L.. -lBoxControlLibrary -Wl,-rpath,@executable_path/..

APP := BoxControlCliTest

.PHONY: all run clean

all: $(APP)

$(APP): main.cpp ../BoxControlLibrary.h ../libBoxControlLibrary.dylib
	$(CXX) $(CXXFLAGS) main.cpp $(LDFLAGS) -o $(APP)

run: all
	./$(APP)

clean:
	rm -f $(APP)
