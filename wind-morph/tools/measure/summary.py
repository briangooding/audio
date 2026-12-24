import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from compare import score, RANGES
for inst in RANGES:
    print(f"{inst:12s} {score(inst):5.1f}")
