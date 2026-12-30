"""Regression control: grant traffic to one source, keep all PHY receivers and stock MACs."""
from pathlib import Path
import subprocess
import tempfile
import json
import csv

root = Path(__file__).resolve().parents[1]
build = root/"build"
src = (root/"sim/sfama.cc").read_text()
# Compile a separate driver from the exact benchmark with only its traffic
# admission restricted. Do not rewrite the benchmark or any ns-3 files.
start = "if (i) for (int k=0; k<3; ++k)"
assert src.count(start)==1
src = "#include <cstdlib>\n" + src.replace(start,
    'if (i && i==std::atoi(std::getenv("SOURCE_ID"))) for (int k=0; k<3; ++k)')
cmd = (root/"build_sfama.sh").read_text().split("root=$(cd ../..",1)[1]
cmd = "set -euo pipefail\nroot=$(cd ../.."+cmd
rows=[]
with tempfile.TemporaryDirectory(dir=build) as tmp:
    path = Path(tmp)
    (path/"one.cc").write_text(src)
    # The executable is one directory deeper than build/sfama.
    script = cmd.replace("sim/sfama.cc",str(path/"one.cc")).replace(
        "build/sfama",str(path/"one")).replace("ORIGIN/../../../","ORIGIN/../../../../")
    subprocess.run(["bash","-ec",script],check=True,cwd=root)
    import os
    for m in (0,1):
        for i in range(1,5):
            r = subprocess.run([path/"one","42","3000",str(m)],cwd=root,check=True,
                               env=dict(os.environ,SOURCE_ID=str(i)),text=True,capture_output=True)
            obj=json.loads(r.stdout.strip().splitlines()[-1])
            assert obj["delivered"]>0 and sum(obj["success"])==obj["success"][i-1]
            assert min(obj["rx"])>0
            rows.append(dict(mode=["dual","single"][m],src=i,seed=42,slots=3000,
                             delivered=obj["delivered"],ack_rx=obj["rx"][3]))
            print("PASS",rows[-1])
(root/"results").mkdir(exist_ok=True)
with (root/"results/sfama_links.csv").open("w",newline="") as f:
    writer=csv.DictWriter(f,fieldnames=list(rows[0]))
    writer.writeheader()
    writer.writerows(rows)
