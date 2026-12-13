# Build the bare-metal ARM application for the ZedBoard with the Vitis 2025.1 Python API.
# Same result as fpga/README.md section 3 (platform from the XSA + application component), without the GUI.
#
# Usage on micro-03:   cd ~/CHE/fpga && vitis -s scripts/build_app.py
# Environment:
#   APP_TAG     name suffix of the application component (default "base" -> knn_app_base)
#   EXTRA_DEFS  extra defines, space separated (e.g. "KNN_FUSED_SERIAL=1 FIXED_NF KNN_ROWS2=1" for CP1's best serial code)
#   FRESH=1     delete the whole workspace first (rebuilds the platform too)
#   KERNEL      v1 (default), v0, v2 or v3 (main_v3.c; EXTRA_DEFS="KNN_TW=.. KNN_NQ=.. KNN_PORTS=..", HW_SUFFIX per variant)
#               v1 (default), v0 or v2: XSA from vivado/, vivado_v0/ or vivado_v2/, platform zed_platform[_v0|_v2]
#               v2 (CP3, fixed point) needs EXTRA_DEFS="FX_FRAC=<F> [FX_MODE=<0|1>]"; it builds with DT=4, USE_SQRT=0
#               and adds knn_fx.c
#   DUAL=1      two-core ARM runs (main_arm.c -DKNN_DUAL=1): adds a standalone domain for CPU1 (USE_AMP=1) to the
#               platform and builds a second application knn_core1_<tag> (main_core1.c) linked at 0x10000000;
#               the core 0 application is limited to 0x00100000..0x0FFFFFFF; mailbox at 0x1F000000 (dual_shared.h).
#               Run with:  CORE1_APP=knn_core1_<tag> scripts/run_board.sh knn_app_<tag> <log_tag>
#   DUAL=2      the same two-core runs in ONE program: CPU0 starts CPU1 on a function (smp_wake.c); no CPU1
#               domain, no USE_AMP, no linker changes. Run with: scripts/run_board.sh knn_app_<tag> <log_tag>
import glob
import os
import re
import shutil
import vitis

HOME   = os.path.expanduser("~/CHE")
FPGA   = f"{HOME}/fpga"
KNN    = f"{HOME}/JACABenchSuite/sources/har-knn"
KERNEL = os.environ.get("KERNEL", "v1")
HWSUF  = os.environ.get("HW_SUFFIX", "")          # e.g. "_111": XSA from vivado_v2_111/, platform zed_platform_v2_111
XSA    = f"{FPGA}/vivado{'' if KERNEL == 'v1' else '_' + KERNEL}{HWSUF}/zed_knn_platform.xsa"
WS     = f"{FPGA}/workspace"
PLAT   = ("zed_platform" if KERNEL == "v1" else f"zed_platform_{KERNEL}") + HWSUF
DOMAIN = "standalone_ps7_cortexa9_0"
DOMAIN1 = "standalone_ps7_cortexa9_1"
DUAL_MODE = os.environ.get("DUAL", "0")            # "0", "1" (two programs) or "2" (one program)
DUAL   = DUAL_MODE == "1"

tag  = os.environ.get("APP_TAG", "base")
app_name = f"knn_app_{tag}"
defs = ["K=3", "DT=2", "SPECIALIZED=1", "SCENARIO_FEATURES=1", "NUM_FEATURES=43",
        "READ=2", "DIMEM=0", "STREAMING=1"] + os.environ.get("EXTRA_DEFS", "").split()
if any(d.startswith("DT=") for d in os.environ.get("EXTRA_DEFS", "").split()):
    defs.remove("DT=2")                            # SW bench: DT from EXTRA_DEFS (3 = 32-bit, 4 = 16-bit fixed point)
if any(d.startswith("K=") for d in os.environ.get("EXTRA_DEFS", "").split()):
    defs.remove("K=3")                             # SW bench: K=5 / K=20 (general-K paths)
SCEN_DIR = "scenario-wisdm"
if "SCENARIO_FEATURES=2" in os.environ.get("EXTRA_DEFS", "").split():   # SW bench on PAMAP2 (90 features)
    defs = [d for d in defs if d not in ("SCENARIO_FEATURES=1", "NUM_FEATURES=43")] + ["NUM_FEATURES=90"]
    SCEN_DIR = "scenario-pamap2"
if KERNEL == "v0":
    defs.append("KNN_KERNEL_V0=1")
if KERNEL == "v2":
    defs = [d for d in defs if d != "DT=2"] + ["DT=4", "KNN_KERNEL_V2=1", "USE_SQRT=0"]
    if not any(d.startswith("FX_FRAC=") for d in defs):
        raise SystemExit("KERNEL=v2 needs EXTRA_DEFS with FX_FRAC=<fraction bits>")
if KERNEL == "v3":                                 # knn_v3: EXTRA_DEFS="KNN_TW=<10|16> KNN_NQ=<n> KNN_PORTS=<1|2>"
    tw = next((d.split("=")[1] for d in defs if d.startswith("KNN_TW=")), "10")
    defs = [d for d in defs if d != "DT=2"] + ["DT=4", "USE_SQRT=0"]
    defs += [] if any(d.startswith("FX_FRAC=") for d in defs) else ["FX_FRAC=13"]
    defs += ["FX_DEC=1", "FX_DECS=4"] if tw == "10" else []
if DUAL_MODE in ("1", "2"):
    defs.append(f"KNN_DUAL={DUAL_MODE}")
cflags  = os.environ.get("CFLAGS", "-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -ftree-vectorize -ffast-math")
cflags += (" " + os.environ["EXTRA_CFLAGS"]) if os.environ.get("EXTRA_CFLAGS") else ""   # ARM flag study (CP3)
OPT     = os.environ.get("OPT", "-O3")
SWBENCH = os.environ.get("SWBENCH") == "1"        # main_swbench.c: ARM-only timing, no FPGA (any platform)
#                                                   SWMAIN=main_a9lat.c: the A9 instruction-level tests instead
# get_3_NN of the baseline keeps BestPoint dist_points[7383] (59 KB) on the stack; the default stack is 8 KB
ldflags = "-Wl,--defsym=_STACK_SIZE=0x100000" + ((" " + os.environ["EXTRA_LDFLAGS"]) if os.environ.get("EXTRA_LDFLAGS") else "")

if os.environ.get("FRESH") == "1" and os.path.isdir(WS):
    shutil.rmtree(WS)

client = vitis.create_client()
client.set_workspace(WS)

# On a brand-new workspace the first platform creation fails ("Couldnt find the src directory for
# empty_application": the workspace's .repo.yaml is not ready yet). The second attempt works.
for attempt in (1, 2):
    if not os.path.isdir(f"{WS}/{PLAT}/export"):
        plat = client.create_platform_component(name=PLAT, hw_design=XSA, os="standalone",
                                                cpu="ps7_cortexa9_0", domain_name=DOMAIN)
        try:
            print(f"PLATFORM_BUILD (attempt {attempt}):", plat.build())
        except Exception as e:   # seen 2026-12-12 on a new platform: "Application error processing RPC"; a 2nd build works
            print(f"PLATFORM_BUILD (attempt {attempt}) failed ({e}); building the same platform again")
            print("PLATFORM_REBUILD:", client.get_component(name=PLAT).build())
    # explicit path: find_platform_in_repos("zed_platform") also matches "zed_platform_v0" (not exact by name)
    xpfm = f"{WS}/{PLAT}/export/{PLAT}/{PLAT}.xpfm"
    if os.path.isfile(xpfm):
        break
    xpfm = None
print("PLATFORM:", xpfm)


def set_ddr_region(app_name, origin, length):
    """Patch the DDR region of the application's linker script (two programs must not overlap)."""
    files = glob.glob(f"{WS}/{app_name}/**/lscript.ld", recursive=True)
    if not files:
        raise SystemExit(f"no lscript.ld under {WS}/{app_name}")
    pat = re.compile(r"(\w*ddr\w*\s*:\s*ORIGIN\s*=\s*)(0x[0-9A-Fa-f]+)(\s*,\s*LENGTH\s*=\s*)(0x[0-9A-Fa-f]+)", re.I)
    for f in files:
        txt = open(f).read()
        new, n = pat.subn(lambda m: f"{m.group(1)}{origin:#x}{m.group(3)}{length:#x}", txt)
        if n != 1:
            print(txt[txt.find("MEMORY"):txt.find("MEMORY") + 600])
            raise SystemExit(f"{f}: expected exactly one DDR region in MEMORY, found {n}: edit it by hand")
        open(f, "w").write(new)
        print("LSCRIPT:", f, f"DDR origin {origin:#x} length {length:#x}")


if DUAL:
    # second standalone domain on CPU1, with USE_AMP=1: its boot code then leaves the L2 cache, the SCU and the
    # global timer (all shared, set up by CPU0) alone
    plat = client.get_component(name=PLAT)
    if not os.path.isdir(f"{WS}/{PLAT}/export/{PLAT}/sw/{DOMAIN1}"):
        dom1 = plat.add_domain(cpu="ps7_cortexa9_1", os="standalone", name=DOMAIN1, display_name=DOMAIN1)
    else:
        dom1 = plat.get_domain(name=DOMAIN1)
    amp_done = False
    for opt, par in (("proc", "proc_extra_compiler_flags"), ("os", "standalone_extra_compiler_flags")):
        try:
            try:
                cur = str(dom1.get_config(option=opt, param=par) or "")
            except Exception:
                cur = ""
            if not cur.strip() or "{" in cur:  # unknown or a report instead of a value: BSP default flags
                cur = "-g -Wall -Wextra -fno-tree-loop-distribute-patterns"
            val = cur if "USE_AMP" in cur else cur.strip() + " -DUSE_AMP=1"
            print(f"USE_AMP via {opt}/{par} = '{val}':", dom1.set_config(option=opt, param=par, value=val))
            amp_done = True
            break
        except Exception as e:  # the parameter name differs between Vitis versions
            print(f"USE_AMP via {opt}/{par} failed: {e}")
    if not amp_done:
        try:
            dom1.report()
        except Exception:
            pass
        raise SystemExit("could not set -DUSE_AMP=1 on the CPU1 domain: set it in the GUI (platform > CPU1 domain > "
                         "compiler flags) and re-run")
    print("PLATFORM_BUILD (with CPU1 domain):", plat.build())
    hits = [f for f in glob.glob(f"{WS}/{PLAT}/ps7_cortexa9_1/**/*", recursive=True)      # CPU1 BSP only, no changelogs
            if f.endswith((".txt", ".cmake", ".json", ".ninja")) and "changelog" not in f.lower() and os.path.isfile(f)
            and "-DUSE_AMP=1" in open(f, errors="ignore").read()]
    print("USE_AMP found in the BSP build files:", hits[:3] if hits else "NO  <-- check before running on the board")

if os.path.isdir(f"{WS}/{app_name}"):
    client.delete_component(app_name)
app = client.create_app_component(name=app_name, platform=xpfm, domain=DOMAIN)
arm_files = [os.environ.get("SWMAIN", "main_swbench.c")] if SWBENCH else ["main_v3.c"] if KERNEL == "v3" else \
            ["main_arm.c"] + {"0": [], "1": ["knn_split.c"], "2": ["knn_split.c", "dual_worker.c", "smp_wake.c"]}[DUAL_MODE]
app.import_files(from_loc=f"{FPGA}/arm", files=arm_files, dest_dir_in_cmp="src")
app.import_files(from_loc=f"{KNN}/knn-ver1.0a/src", files=["knn.c", "utils.c", "features.c"] + (["knn_fx.c"] if KERNEL in ("v2", "v3") or SWBENCH else []),
                 dest_dir_in_cmp="src")
app.set_app_config(key="USER_INCLUDE_DIRECTORIES", values=[f"{KNN}/knn-ver1.0a/src", f"{KNN}/{SCEN_DIR}", f"{FPGA}/arm"])
app.set_app_config(key="USER_COMPILE_DEFINITIONS", values=defs)
app.set_app_config(key="USER_COMPILE_OPTIMIZATION_LEVEL", values=OPT)
app.set_app_config(key="USER_COMPILE_OTHER_FLAGS", values=cflags)
app.set_app_config(key="USER_LINK_OTHER_FLAGS", values=ldflags)
app.set_app_config(key="USER_LINK_LIBRARIES", values=["m"])   # libm: rint() of the fixed-point conversion (not inlined on ARMv7)
app.get_app_config()
if DUAL:
    set_ddr_region(app_name, 0x00100000, 0x0FF00000)            # core 0: 0x00100000 .. 0x0FFFFFFF
print("APP_BUILD:", app.build())
print("ELF:", f"{WS}/{app_name}/build/{app_name}.elf")

if DUAL:
    app1_name = f"knn_core1_{tag}"
    if os.path.isdir(f"{WS}/{app1_name}"):
        client.delete_component(app1_name)
    app1 = client.create_app_component(name=app1_name, platform=xpfm, domain=DOMAIN1)
    app1.import_files(from_loc=f"{FPGA}/arm", files=["main_core1.c", "knn_split.c", "dual_worker.c"], dest_dir_in_cmp="src")
    app1.import_files(from_loc=f"{KNN}/knn-ver1.0a/src",
                      files=["knn.c", "utils.c", "features.c"] + (["knn_fx.c"] if KERNEL in ("v2", "v3") or SWBENCH else []), dest_dir_in_cmp="src")
    app1.set_app_config(key="USER_INCLUDE_DIRECTORIES", values=[f"{KNN}/knn-ver1.0a/src", f"{KNN}/scenario-wisdm", f"{FPGA}/arm"])
    app1.set_app_config(key="USER_COMPILE_DEFINITIONS", values=defs)
    app1.set_app_config(key="USER_COMPILE_OPTIMIZATION_LEVEL", values=OPT)
    app1.set_app_config(key="USER_COMPILE_OTHER_FLAGS", values=cflags)
    app1.set_app_config(key="USER_LINK_OTHER_FLAGS", values=ldflags)
    app1.set_app_config(key="USER_LINK_LIBRARIES", values=["m"])   # libm: rint() of the fixed-point conversion (not inlined on ARMv7)
    set_ddr_region(app1_name, 0x10000000, 0x0F000000)           # core 1: 0x10000000 .. 0x1EFFFFFF
    print("APP1_BUILD:", app1.build())
    print("ELF1:", f"{WS}/{app1_name}/build/{app1_name}.elf")
vitis.dispose()
