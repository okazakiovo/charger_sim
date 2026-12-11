# charger-sim - 充电桩报文模拟与协议测试工具
#
# Linux / macOS / Git-Bash:
#   make         编译
#   make test    编译并运行单元测试
#   make run     跑 normal 场景
#   make clean   清理
#
# Windows 没有 make 的话，直接双击 build.bat。

CC       ?= gcc
CFLAGS   ?= -std=c99 -Wall -Wextra -O2
INC      := -Iinclude

APP_SRC  := src/main.c src/protocol.c src/codec.c src/simulate.c src/util.c
LIB_SRC  := src/protocol.c src/codec.c src/util.c
OBJ      := $(APP_SRC:.c=.o)
BIN      := charger-sim

.PHONY: all run test clean

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(OBJ) -o $(BIN)

%.o: %.c
	$(CC) $(CFLAGS) $(INC) -c $< -o $@

run: $(BIN)
	./$(BIN) --run normal

test:
	$(CC) $(CFLAGS) $(INC) -o test_codec test/test_codec.c $(LIB_SRC)
	./test_codec

clean:
	rm -f $(OBJ) $(BIN) $(BIN).exe test_codec test_codec.exe
