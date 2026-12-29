CXX = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra
IFLAGS = -I documentation -I engine -I evaluator/classical_eval

TARGET = necai_engine

SRCS = main.cpp \
       documentation/board.cpp \
       documentation/moves.cpp \
       documentation/move.cpp \
       evaluator/classical_eval/eval.cpp \
       engine/search.cpp

OBJS = $(SRCS:.cpp=.o)

EVAL_STREAM = eval_stream
EVAL_STREAM_SRCS = evaluator/classical_eval/eval_stream.cpp \
                   documentation/board.cpp \
                   documentation/moves.cpp \
                   documentation/move.cpp \
                   evaluator/classical_eval/eval.cpp
EVAL_STREAM_OBJS = $(EVAL_STREAM_SRCS:.cpp=.o)

TOP_MOVES = top_moves
TOP_MOVES_SRCS = engine/top_moves.cpp \
                 documentation/board.cpp \
                 documentation/moves.cpp \
                 documentation/move.cpp \
                 evaluator/classical_eval/eval.cpp \
                 engine/search.cpp
TOP_MOVES_OBJS = $(TOP_MOVES_SRCS:.cpp=.o)

# Browser build of the engine (needs Emscripten: brew install emscripten). The output is
# committed, so building the frontend doesn't need Emscripten.
EMXX = em++
WASM_OUT = frontend/src/engine/necai_engine.js
WASM_SRCS = engine/wasm_api.cpp \
            documentation/board.cpp \
            documentation/moves.cpp \
            documentation/move.cpp \
            evaluator/classical_eval/eval.cpp \
            engine/search.cpp
WASM_FLAGS = -std=c++17 -O3 -sMODULARIZE -sEXPORT_ES6 -sSINGLE_FILE -sALLOW_MEMORY_GROWTH \
             -sENVIRONMENT=web,worker -sEXPORTED_FUNCTIONS=_necai_search -sEXPORTED_RUNTIME_METHODS=cwrap

# Neural model for the browser: make model [PT=path/to/model.pt], then upload MODEL_OUT
PT ?= evaluator/neural_eval/necai_eval_jit.pt
MODEL_OUT = frontend/public/models/necai_eval.onnx

.PHONY: all clean wasm model book

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(OBJS)

$(EVAL_STREAM): $(EVAL_STREAM_OBJS)
	$(CXX) $(CXXFLAGS) -o $(EVAL_STREAM) $(EVAL_STREAM_OBJS)

$(TOP_MOVES): $(TOP_MOVES_OBJS)
	$(CXX) $(CXXFLAGS) -o $(TOP_MOVES) $(TOP_MOVES_OBJS)

wasm: $(WASM_OUT)

$(WASM_OUT): $(WASM_SRCS) $(wildcard documentation/*.h engine/*.h evaluator/classical_eval/*.h)
	$(EMXX) $(WASM_FLAGS) $(IFLAGS) $(WASM_SRCS) -o $@

model:
	mkdir -p $(dir $(MODEL_OUT))
	uv run --with onnx --with onnxscript python -m evaluator.neural_eval.export_onnx $(PT) $(MODEL_OUT)

book:
	uv run python api/export_book.py

# -MMD -MP writes a .d file per object listing the headers it includes, so editing a header rebuilds its users.
%.o: %.cpp
	$(CXX) $(CXXFLAGS) $(IFLAGS) -MMD -MP -c $< -o $@

-include $(sort $(OBJS:.o=.d) $(EVAL_STREAM_OBJS:.o=.d) $(TOP_MOVES_OBJS:.o=.d))

clean:
	rm -f $(OBJS) $(EVAL_STREAM_OBJS) $(TOP_MOVES_OBJS) $(TARGET) $(EVAL_STREAM) $(TOP_MOVES)
	rm -f $(OBJS:.o=.d) $(EVAL_STREAM_OBJS:.o=.d) $(TOP_MOVES_OBJS:.o=.d)
