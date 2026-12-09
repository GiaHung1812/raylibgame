PROJECT_NAME  ?= main
RAYLIB_PATH   ?= C:/raylib/raylib
COMPILER_PATH ?= C:/raylib/w64devkit/bin
BUILD_MODE    ?= RELEASE

ifeq ($(OS),Windows_NT)
    export PATH := $(COMPILER_PATH):$(PATH)
    EXT         := .exe
    LDLIBS      := -lraylib -lopengl32 -lgdi32 -lwinmm
    RC_DATA     := $(RAYLIB_PATH)/src/raylib.rc.data
else
    EXT         :=
    LDLIBS      := -lraylib -lGL -lm -lpthread -ldl -lrt -lX11
    RC_DATA     :=
endif

CXX      := g++
SRC_DIR  := src
OBJ_DIR  := obj
SRCS     := $(wildcard $(SRC_DIR)/*.cpp)
OBJS     := $(patsubst $(SRC_DIR)/%.cpp,$(OBJ_DIR)/%.o,$(SRCS))
DEPS     := $(OBJS:.o=.d)
TARGET   := $(PROJECT_NAME)$(EXT)

CXXFLAGS := -std=c++17 -Wall -Wextra -Wno-missing-braces -D_DEFAULT_SOURCE -DPLATFORM_DESKTOP
CXXFLAGS += -I$(SRC_DIR) -isystem $(RAYLIB_PATH)/src -isystem $(RAYLIB_PATH)/src/external
CXXFLAGS += -MMD -MP

ifeq ($(BUILD_MODE),DEBUG)
    CXXFLAGS += -g -O0
    LDFLAGS  :=
else
    CXXFLAGS += -O1
    LDFLAGS  := -s
endif

LDFLAGS  += -L. -L$(RAYLIB_PATH)/src

.PHONY: all clean run test

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) -o $@ $(OBJS) $(RC_DATA) $(LDFLAGS) $(LDLIBS)

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cpp | $(OBJ_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(OBJ_DIR):
ifeq ($(OS),Windows_NT)
	@if not exist $(OBJ_DIR) mkdir $(OBJ_DIR)
else
	@mkdir -p $(OBJ_DIR)
endif

run: all
ifeq ($(OS),Windows_NT)
	$(TARGET)
else
	./$(TARGET)
endif

TEST_TARGET := $(OBJ_DIR)/test_core$(EXT)
TEST_SRCS   := tests/test_core.cpp src/collisions.cpp src/pathfinding.cpp src/player.cpp src/item.cpp src/crafting.cpp src/lore.cpp

test: | $(OBJ_DIR)
	$(CXX) $(CXXFLAGS) $(TEST_SRCS) -o $(TEST_TARGET) $(LDFLAGS) $(LDLIBS)
ifeq ($(OS),Windows_NT)
	$(OBJ_DIR)\test_core$(EXT)
else
	./$(TEST_TARGET)
endif

clean:
ifeq ($(OS),Windows_NT)
	@if exist $(OBJ_DIR) rmdir /s /q $(OBJ_DIR)
	@if exist $(TARGET) del /q $(TARGET)
else
	rm -rf $(OBJ_DIR) $(TARGET)
endif

-include $(DEPS)
