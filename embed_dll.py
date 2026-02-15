import sys
import os

def main():
    dll_path = "auth_bypass.dll"
    header_path = "embedded_dll.h"

    if not os.path.exists(dll_path):
        print(f"[!] {dll_path} not found!")
        sys.exit(1)

    print(f"[*] Reading {dll_path}...")
    with open(dll_path, "rb") as f:
        data = f.read()

    print(f"[*] Writing {header_path} ({len(data)} bytes)...")
    with open(header_path, "w") as f:
        f.write("// Auto-generated embedded DLL data\n")
        f.write(f"// Size: {len(data)} bytes\n\n")
        f.write(f"static const unsigned int EMBEDDED_DLL_SIZE = {len(data)};\n\n")
        f.write("static const unsigned char EMBEDDED_DLL_DATA[] = {\n")
        
        for i, byte in enumerate(data):
            if i % 12 == 0:
                f.write("    ")
            f.write(f"0x{byte:02X}, ")
            if i % 12 == 11:
                f.write("\n")
        
        f.write("\n};\n")
    
    print("[+] Done!")

if __name__ == "__main__":
    main()
