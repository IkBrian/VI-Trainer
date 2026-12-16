# Disassemble the game exe at an RVA: python tools/dis.py <exe> <rva hex> [count]
import sys, pefile, capstone
pe = pefile.PE(sys.argv[1], fast_load=True)
rva = int(sys.argv[2], 16); n = int(sys.argv[3]) if len(sys.argv) > 3 else 60
data = pe.get_data(rva, n * 15)
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
for i, ins in enumerate(md.disasm(data, rva)):
    if i >= n: break
    print(f"{ins.address:08X}  {ins.mnemonic:8} {ins.op_str}")
