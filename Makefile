CC=gcc
DB=gdb

CFLAGS=-Werror -Wall -Wvla -Wextra -funsigned-char -I$(INCLUDE_DIR) -DLOG_COLOR
DEBUG_FLAGS=-g$(DB) -DDEBUG -fsanitize=address
RELEASE_FLAGS=-O2 -DNDEBUG

SRC_DIR=src
OBJ_DIR=obj
BIN_DIR=bin
INCLUDE_DIR=include
INPUT_FILE_DIR=input
OUTPUT_DIR=output

PROCESSES=responsabile_mensa operatore utente communication_disorder add_new_users terminale
PROCESS_SRCS=$(addsuffix .c, $(PROCESSES))

COMMON_SRCS=$(filter-out $(PROCESS_SRCS),$(notdir $(wildcard $(SRC_DIR)/*.c)))
COMMON_OBJS=$(addprefix $(OBJ_DIR)/,$(COMMON_SRCS:.c=.o))

MAIN=$(BIN_DIR)/responsabile_mensa
CONFIG_FILE=$(INPUT_FILE_DIR)/config_dati.conf
CONFIG_OVERLOAD=$(INPUT_FILE_DIR)/config_overload.conf
CONFIG_TIMEOUT=$(INPUT_FILE_DIR)/config_timeout.conf
MENU_FILE=$(INPUT_FILE_DIR)/menu.txt
TOKEN_KEY_FILE=$(INPUT_FILE_DIR)/token.key

all: release

$(OUTPUT_DIR):
	mkdir -p $@

$(BIN_DIR):
	mkdir -p $@

$(OBJ_DIR):
	mkdir -p $@

$(BIN_DIR)/%: $(OBJ_DIR)/%.o $(COMMON_OBJS) | $(BIN_DIR) $(OUTPUT_DIR)
	$(CC) $(CFLAGS) -o $@ $^ -lm

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c | $(OBJ_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

debug: CFLAGS+=$(DEBUG_FLAGS)
debug: compile

release: CFLAGS+=$(RELEASE_FLAGS)
release: compile

compile: $(addprefix $(BIN_DIR)/, $(PROCESSES))

run: all
	$(MAIN) $(TOKEN_KEY_FILE) $(CONFIG_FILE) $(MENU_FILE)

overload: all
	$(MAIN) $(TOKEN_KEY_FILE) $(CONFIG_OVERLOAD) $(MENU_FILE)

timeout: all
	$(MAIN) $(TOKEN_KEY_FILE) $(CONFIG_TIMEOUT) $(MENU_FILE)

$(DB): debug
	$(DB) --args $(MAIN) $(TOKEN_KEY_FILE) $(CONFIG_FILE) $(MENU_FILE)

status:
	ipcs
	ps aux | grep operatore
	ps aux | grep utente
	ps aux | grep responsabile_mensa

clean:
	rm -rf $(OBJ_DIR)/* $(BIN_DIR)/* $(OUTPUT_DIR)/*

free:
	-ipcrm --all
	-killall -sSIGKILL operatore
	-killall -sSIGKILL utente
	-killall -sSIGKILL responsabile_mensa
