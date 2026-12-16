CC      := gcc
CFLAGS  := -Wall -Wextra -std=gnu11 -g -O2 -Iinclude
LDFLAGS := -lm

SRC_DIR := src
OBJ_DIR := build
BIN_DIR := bin
TARGET  := $(BIN_DIR)/fork_gorev

SRCS := $(wildcard $(SRC_DIR)/*.c)
OBJS := $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(SRCS))

.PHONY: all run crash clean

all: $(TARGET)

$(TARGET): $(OBJS) | $(BIN_DIR)
	$(CC) $(OBJS) -o $@ $(LDFLAGS)

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c $(wildcard include/*.h) | $(OBJ_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ_DIR) $(BIN_DIR):
	mkdir -p $@

run: $(TARGET)
	./$(TARGET)

# 3. gorevin child'i SIGSEGV ile coker -> sonlanma takibini gosterir
crash: $(TARGET)
	./$(TARGET) --crash 3

clean:
	rm -rf $(OBJ_DIR) $(BIN_DIR)
