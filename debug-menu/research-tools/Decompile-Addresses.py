# Decompile the functions containing one or more addresses supplied to a
# Ghidra headless run, e.g. -postScript Decompile-Addresses.py 0x0040e838.

from ghidra.app.decompiler import DecompInterface

decompiler = DecompInterface()
decompiler.openProgram(currentProgram)

seen = set()
for value in getScriptArgs():
    address = toAddr(value)
    function = getFunctionContaining(address)
    if function is None or function.getEntryPoint() in seen:
        print("No function containing {}".format(address))
        continue
    seen.add(function.getEntryPoint())
    print("\n===== {} @ {} (query {}) =====".format(
        function.getName(), function.getEntryPoint(), address))
    result = decompiler.decompileFunction(function, 60, monitor)
    if not result.decompileCompleted():
        print("Decompile failed: {}".format(result.getErrorMessage()))
        continue
    print(result.getDecompiledFunction().getC())

decompiler.dispose()
