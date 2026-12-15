CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2 -Isrc

BUILD_DIR = build
SERVER_BIN = werewolf_server
CLIENT_BIN = werewolf_client

COMMON_SRCS = src/common/protocol.cpp
SERVER_SRCS = src/server/game_state.cpp src/server/server.cpp
CLIENT_SRCS = src/client/client.cpp

COMMON_OBJS = $(BUILD_DIR)/protocol.o
SERVER_OBJS = $(BUILD_DIR)/game_state.o $(BUILD_DIR)/server.o
CLIENT_OBJS = $(BUILD_DIR)/client.o

all: $(SERVER_BIN) $(CLIENT_BIN)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/protocol.o: src/common/protocol.cpp src/common/protocol.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/game_state.o: src/server/game_state.cpp src/server/game_state.h src/common/protocol.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/server.o: src/server/server.cpp src/server/game_state.h src/common/protocol.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/client.o: src/client/client.cpp src/common/protocol.h | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(SERVER_BIN): $(COMMON_OBJS) $(SERVER_OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(CLIENT_BIN): $(COMMON_OBJS) $(CLIENT_OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@

clean:
	rm -rf $(BUILD_DIR) $(SERVER_BIN) $(CLIENT_BIN)

.PHONY: all clean
