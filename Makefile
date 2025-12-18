CC=gcc
DB=gdb

#-Wextra -Werror
CFLAGS=-Wall -Wvla -Wextra -I$(INCLUDE_DIR) -D_GNU_SOURCE -DLOG_COLOR -lm
DEBUG_FLAGS=-g$(DB) -DDEBUG -fsanitize=address
RELEASE_FLAGS=-O2 -s -DNDEBUG

SRC_DIR=src
OBJ_DIR=obj
BIN_DIR=bin
INCLUDE_DIR=include
INPUT_FILE_DIR=input

UTILITY_HEADER=$(INCLUDE_DIR)/utility.h
UTILITY_SRC=$(SRC_DIR)/utility.c
UTILITY=$(OBJ_DIR)/utility.o

MAIN=$(BIN_DIR)/responsabile_mensa
CONFIG_FILE=$(INPUT_FILE_DIR)/config_dati.conf
MENU_FILE=$(INPUT_FILE_DIR)/menu.txt
TOKEN_KEY_FILE=$(INPUT_FILE_DIR)/token.key

PROCESSES=responsabile_mensa operatore utente

all: debug

$(BIN_DIR):
	mkdir -p $@

$(OBJ_DIR):
	mkdir -p $@

$(BIN_DIR)/%: $(OBJ_DIR)/%.o $(UTILITY) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c | $(OBJ_DIR)
	$(CC) $(CFLAGS) -c $^ -o $@

$(UTILITY): $(UTILITY_SRC) $(UTILITY_HEADER) | $(OBJ_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

debug: CFLAGS+=$(DEBUG_FLAGS)
debug: compile

release: CFLAGS+=$(RELEASE_FLAGS)
release: compile

compile: $(addprefix $(BIN_DIR)/, $(PROCESSES))

run:
	$(MAIN) $(TOKEN_KEY_FILE) $(CONFIG_FILE) $(MENU_FILE)

$(DB):
	$(DB) --args $(MAIN) $(TOKEN_KEY_FILE) $(CONFIG_FILE) $(MENU_FILE)

clean:
	rm -rf $(OBJ_DIR)/* $(BIN_DIR)/*
