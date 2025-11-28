CC=gcc
DB=gdb

CFLAGS=-Wall -Wvla -Wextra -I$(INCLUDE_DIR) -D_GNU_SOURCE
DEBUG_FLAGS=-g$(DB) -DDEBUG -fsanitize=address
RELEASE_FLAGS=-O2 -s -DNDEBUG

SRC_DIR=src
OBJ_DIR=obj
BIN_DIR=bin
INCLUDE_DIR=include

UTILITY_HEADER=$(INCLUDE_DIR)/utility.h
UTILITY_SRC=$(SRC_DIR)/utility.c
UTILITY=$(OBJ_DIR)/utility.o

PROCESSES=responsabile_mensa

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

clean:
	rm -rf $(OBJ_DIR)/* $(BIN_DIR)/*
