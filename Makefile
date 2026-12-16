CC      := gcc
CFLAGS  := -Wall -Wextra -std=gnu11 -g -O2 -Iinclude -Igui/include
LDFLAGS := -lm

SRC_DIR := src
OBJ_DIR := build
BIN_DIR := bin
TARGET  := $(BIN_DIR)/fork_gorev

# Terminal programi, hesaplamalar icin arayuzle ayni calc_ops.c'yi kullanir
SRCS := $(wildcard $(SRC_DIR)/*.c) gui/src/calc_ops.c
OBJS := $(addprefix $(OBJ_DIR)/,$(notdir $(SRCS:.c=.o)))
vpath %.c $(SRC_DIR) gui/src

.PHONY: all run crash clean gui gui-run gui-test

all: $(TARGET)

$(TARGET): $(OBJS) | $(BIN_DIR)
	$(CC) $(OBJS) -o $@ $(LDFLAGS)

$(OBJ_DIR)/%.o: %.c $(wildcard include/*.h gui/include/*.h) | $(OBJ_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ_DIR) $(BIN_DIR):
	mkdir -p $@

run: $(TARGET)
	./$(TARGET)

# 8. gorevin (Asal sayi) child'i SIGSEGV ile coker -> sonlanma takibini gosterir
crash: $(TARGET)
	./$(TARGET) --crash 8

clean:
	rm -rf $(OBJ_DIR) $(BIN_DIR)

# ------------------------------------------------------------------
# Hesap makinesi arayuzu (GTK3)
#   Gereken paket:  sudo apt install libgtk-3-dev pkg-config
# ------------------------------------------------------------------
GUI_DIR    := gui
GUI_CFLAGS := -Wall -Wextra -std=gnu11 -O2 -I$(GUI_DIR)/include
GUI_CORE   := $(GUI_DIR)/src/calc_ops.c $(GUI_DIR)/src/calc_worker.c
GUI_HDRS   := $(wildcard $(GUI_DIR)/include/*.h)
GUI_TARGET := $(BIN_DIR)/hesap_makinesi
GUI_TEST   := $(BIN_DIR)/calc_test

gui: $(GUI_TARGET)

$(GUI_TARGET): $(GUI_CORE) $(GUI_DIR)/src/calc_gui.c $(GUI_HDRS) | $(BIN_DIR)
	$(CC) $(GUI_CFLAGS) `pkg-config --cflags gtk+-3.0` $(GUI_CORE) $(GUI_DIR)/src/calc_gui.c -o $@ `pkg-config --libs gtk+-3.0` -lm

gui-run: $(GUI_TARGET)
	./$(GUI_TARGET)

# Arayuz olmadan cekirdek testi (GTK gerekmez)
$(GUI_TEST): $(GUI_CORE) $(GUI_DIR)/test/calc_test.c $(GUI_HDRS) | $(BIN_DIR)
	$(CC) $(GUI_CFLAGS) $(GUI_CORE) $(GUI_DIR)/test/calc_test.c -o $@ -lm

gui-test: $(GUI_TEST)
	./$(GUI_TEST)
