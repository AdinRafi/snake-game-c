ifeq ($(findstring sh, $(SHELL)), sh)
	RM = rm -f 
else
	RM = del /Q /F
endif

CC = gcc

FLAGS = -Wall -Werror -std=c99 

# Konfigurasi untuk library SDL (shell) agar memakai perintah MSYS2
SDL_CONFIG = $(shell pkg-config --cflags --libs sdl2 sdl2_ttf)

SOURCES = $(wildcard *.c)
OBJECTS = $(SOURCES:.c=.o)

.PHONY = default clean

TARGET_NAME = game

default: $(OBJECTS) 
	$(CC) $(FLAGS) $(OBJECTS) $(SDL_CONFIG) -o $(TARGET_NAME)

%.o: %.c
	$(CC) $(FLAGS) $(SDL_CONFIG) -c $< -o $@

clean:
	$(RM) $(TARGET_NAME).exe *.o 
