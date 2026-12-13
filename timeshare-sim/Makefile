# Makefile — Time-Sharing Simulation (AOL Operating System)
#
#   make           build ./timeshare
#   make run       build, then run the built-in demo
#   make demo      build, then run the staggered-arrival scenario
#   make clean     remove build artefacts
#
# Needs gcc + make:  sudo apt install build-essential

CC      := gcc
CFLAGS  := -Wall -Wextra -O2 -std=c11 -Iinclude
SRC     := src/main.c src/scheduler.c src/worker.c
OBJ     := $(SRC:.c=.o)
TARGET  := timeshare

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET) -q 1000

demo: $(TARGET)
	./$(TARGET) -q 1000 -w 6,3,5,2 -a 0,0,2,4

clean:
	rm -f $(OBJ) $(TARGET)

.PHONY: run demo clean
