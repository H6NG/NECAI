"""
Export the TorchScript model to ONNX so the browser can run it with onnxruntime-web.
Weights are stored as FP16 and cast back to FP32 when loaded: half the download,
FP32 math (FP16 compute saturates on this model).

Usage:
    uv run --with onnx --with onnxscript python -m evaluator.neural_eval.export_onnx [model.pt] [out.onnx]
    (or: make model PT=path/to/model.pt)

The browser encodes positions with frontend/src/engine/encode.js, a port of
board_to_tensor_and_scalars in struct.py. A model with different inputs needs both updated.
"""
import sys
from pathlib import Path

import numpy as np
import onnx
import torch
from onnx import TensorProto, helper, numpy_helper

HERE = Path(__file__).resolve().parent
JIT_FILE = HERE / "necai_eval_jit.pt"
ONNX_FILE = HERE / "necai_eval.onnx"


def constants_to_initializers(model):
    # The TorchScript model is frozen, so its weights export as Constant nodes.
    nodes = []
    for node in model.graph.node:
        if node.op_type == "Constant" and node.attribute[0].name == "value":
            array = numpy_helper.to_array(node.attribute[0].t)
            model.graph.initializer.append(numpy_helper.from_array(array, node.output[0]))
        else:
            nodes.append(node)
    del model.graph.node[:]
    model.graph.node.extend(nodes)


def store_weights_as_fp16(model):
    casts = []
    for init in model.graph.initializer:
        array = numpy_helper.to_array(init)
        if array.dtype == np.float32 and array.size > 1024:
            name = init.name
            init.CopyFrom(numpy_helper.from_array(array.astype(np.float16), name + "_fp16"))
            casts.append(helper.make_node("Cast", [name + "_fp16"], [name], to=TensorProto.FLOAT))
    nodes = casts + list(model.graph.node)
    del model.graph.node[:]
    model.graph.node.extend(nodes)


def main():
    jit_file = Path(sys.argv[1]) if len(sys.argv) > 1 else JIT_FILE
    onnx_file = Path(sys.argv[2]) if len(sys.argv) > 2 else ONNX_FILE

    model = torch.jit.load(str(jit_file), map_location="cpu").eval()
    example = (torch.zeros(1, 18, 8, 8), torch.zeros(1, 8))
    torch.onnx.export(
        model, example, str(onnx_file),
        input_names=["board", "scalars"], output_names=["eval"],
        dynamic_axes={"board": {0: "n"}, "scalars": {0: "n"}, "eval": {0: "n"}},
        opset_version=17, dynamo=False,
    )

    exported = onnx.load(str(onnx_file))
    constants_to_initializers(exported)
    store_weights_as_fp16(exported)
    onnx.checker.check_model(exported)
    onnx.save(exported, str(onnx_file))

    print(f"Saved ONNX model to {onnx_file}")
    print(f"Size: {onnx_file.stat().st_size / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
