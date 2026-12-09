# Build dengan: mingw32-make
# Dibutuhkan MSYS2 UCRT64 (gcc + raylib) di C:\msys64\ucrt64.

CC     = gcc
CFLAGS = -std=c99 -O2 -Wall -Wextra
TARGET = game.exe
SRC    = main.c menu.c songselect.c
RAYLIB = -IC:/msys64/ucrt64/include -LC:/msys64/ucrt64/lib -lraylib -lglfw3 -lgdi32

all: $(TARGET)

$(TARGET): $(SRC) menu.h songselect.h
	$(CC) $(CFLAGS) $(SRC) -o $@ $(RAYLIB)

run: $(TARGET)
	./$(TARGET)

clean:
	-cmd /c "del /Q $(TARGET)"

.PHONY: all run clean
