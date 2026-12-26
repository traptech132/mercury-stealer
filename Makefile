CXX = C:\msys64\ucrt64\bin\g++.exe
RC = C:\msys64\ucrt64\bin\windres.exe
CXXFLAGS = -Os -s -static -std=c++17 -fno-exceptions -fno-rtti -Wall -Wextra -Wno-cast-function-type -Wno-missing-field-initializers
LDFLAGS = -mwindows -lwinhttp -lwininet -liphlpapi -lcrypt32 -lws2_32 -lshlwapi -lole32 -lgdi32 -lgdiplus -ladvapi32 -luser32 -static
SRCDIR = src
BINDIR = bin
SOURCES = $(SRCDIR)/main.cpp $(SRCDIR)/antidebug.cpp $(SRCDIR)/stealer.cpp $(SRCDIR)/exfil.cpp
RESOURCE = $(SRCDIR)/resource.o
OBJECTS = $(SOURCES:.cpp=.o) $(RESOURCE)
TARGET = "$(BINDIR)/MicrosoftEdgeUpdate.exe"

.PHONY: all clean run

all: $(TARGET)

$(RESOURCE): $(SRCDIR)/resource.rc
	$(RC) -i $< -o $@

$(TARGET): $(OBJECTS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)
	@echo Build complete: $@

$(SRCDIR)/%.o: $(SRCDIR)/%.cpp
	$(CXX) $(CXXFLAGS) -I$(SRCDIR) -c -o $@ $<

clean:
	-del /Q $(SRCDIR)\\*.o 2>nul
	-del /Q $(BINDIR)\\MicrosoftEdgeUpdate.exe 2>nul
	-del /Q $(BINDIR)\\Micros0ft Edge.exe 2>nul
	-del /Q $(BINDIR)\\stealer.exe 2>nul
