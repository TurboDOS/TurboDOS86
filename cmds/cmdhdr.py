"""cmdhdr.py X.com X.map X.CMD: a .com image as a .CMD of one group (8080 model), with room for data and stack, and up to 64 KB"""
import re, struct, sys
com, out = open(sys.argv[1], "rb").read(), sys.argv[3]
size = int(re.search(r"Memory size:\s+([0-9a-f]+)", open(sys.argv[2]).read()).group(1), 16)
top = re.search(r"0000:([0-9a-f]{4})[*+ ]*\s+_stktop", open(sys.argv[2]).read())
end = int(top.group(1), 16)
image = bytes(256) + com
image += bytes(-len(image) % 16)
head = struct.pack("<BHHHH", 1, len(image) // 16, 0, (end + 15) // 16, 0x1000).ljust(128, b"\0")
open(out, "wb").write(head + image)
print(out, 128 + len(image), "bytes, code and data", len(com), "memory", end)
