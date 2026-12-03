#!/usr/bin/env python3
"""
Model Conversion Script for AimBuddy AI Upgrade
Converts PyTorch/ONNX models to MNN format for Android deployment.

Usage:
    python3 convert_model.py --source yolov8n.onnx --output yolov8n.mnn --input-size 320
    python3 convert_model.py --source rtm_det_tiny.onnx --output rtm_det_tiny.mnn --input-size 320
"""

import argparse
import subprocess
import os
import sys
import urllib.request
import zipfile

def download_mnn_tool(version="2.0.0"):
    """Download MNN converter tool"""
    url = f"https://github.com/alibaba/MNN/releases/download/{version}/MNN_Converter.zip"
    zip_path = "/tmp/mnn_converter.zip"
    
    if not os.path.exists("/tmp/MNNConverter"):
        print(f"Downloading MNN Converter {version}...")
        urllib.request.urlretrieve(url, zip_path)
        with zipfile.ZipFile(zip_path, 'r') as zip_ref:
            zip_ref.extractall("/tmp/MNNConverter")
    
    return "/tmp/MNNConverter/MNNConvert"

def convert_onnx_to_mnn(onnx_path, mnn_path, input_size=320, mean="0.485,0.456,0.406", std="0.229,0.224,0.225"):
    """Convert ONNX model to MNN format"""
    converter = download_mnn_tool()
    
    cmd = [
        converter,
        "-f", "ONNX",
        "--modelFile", onnx_path,
        "--MNNModel", mnn_path,
        "--bizCode", "aimbuddy",
        "--inputName", "images",
        "--inputDims", f"[1,3,{input_size},{input_size}]",
        "--meanValues", mean,
        "--normValues", std,
        "--fp16",  # FP16 for faster inference on NPU
    ]
    
    print(f"Converting {onnx_path} -> {mnn_path}")
    print("Command:", " ".join(cmd))
    
    result = subprocess.run(cmd, capture_output=True, text=True)
    
    if result.returncode != 0:
        print("ERROR: Conversion failed")
        print(result.stderr)
        return False
    
    print(result.stdout)
    print(f"SUCCESS: {mnn_path} created")
    return True

def convert_pytorch_to_onnx(pth_path, onnx_path, input_size=320, num_classes=80):
    """Convert PyTorch .pth to ONNX (requires torch installed)"""
    try:
        import torch
    except ImportError:
        print("ERROR: PyTorch not installed. Install with: pip install torch")
        return False
    
    print(f"Converting PyTorch {pth_path} -> ONNX {onnx_path}")
    # This is model-specific; you'll need to adapt based on your model architecture
    # Example for YOLO-style:
    # model = YourModel(num_classes=num_classes)
    # model.load_state_dict(torch.load(pth_path))
    # model.eval()
    # dummy = torch.randn(1, 3, input_size, input_size)
    # torch.onnx.export(model, dummy, onnx_path, opset_version=11)
    print("NOTE: This step requires model-specific code. Adapt for your architecture.")
    return True

def quantize_mnn(mnn_path, int8_path=None):
    """Quantize MNN model to INT8 for even faster inference"""
    if int8_path is None:
        int8_path = mnn_path.replace(".mnn", "_int8.mnn")
    
    converter = download_mnn_tool()
    
    # MNN quantization requires a calibration dataset
    # This is a placeholder - implement with your calibration images
    print(f"INT8 quantization: {mnn_path} -> {int8_path}")
    print("NOTE: INT8 quantization requires calibration dataset")
    print("Use MNN quantization tool with representative images")
    
    return int8_path

def main():
    parser = argparse.ArgumentParser(description='Convert models for AimBuddy AI')
    parser.add_argument('--source', required=True, help='Input model path (.onnx or .pth)')
    parser.add_argument('--output', required=True, help='Output model path (.mnn)')
    parser.add_argument('--input-size', type=int, default=320, help='Model input size')
    parser.add_argument('--mean', default='0.485,0.456,0.406', help='Mean values for normalization')
    parser.add_argument('--std', default='0.229,0.224,0.225', help='Std values for normalization')
    parser.add_argument('--fp16', action='store_true', default=True, help='Use FP16 precision')
    parser.add_argument('--int8', action='store_true', help='Quantize to INT8')
    
    args = parser.parse_args()
    
    if args.source.endswith('.pth'):
        onnx_path = args.source.replace('.pth', '.onnx')
        if not convert_pytorch_to_onnx(args.source, onnx_path, args.input_size):
            sys.exit(1)
        args.source = onnx_path
    
    success = convert_onnx_to_mnn(
        args.source, args.output,
        input_size=args.input_size,
        mean=args.mean,
        std=args.std
    )
    
    if not success:
        sys.exit(1)
    
    if args.int8:
        quantize_mnn(args.output)
    
    print("\n=== Conversion Complete ===")
    print(f"Model: {args.output}")
    print(f"Input size: {args.input_size}x{args.input_size}")
    print("Copy this .mnn file to your Android device assets/models/")

if __name__ == '__main__':
    main()
