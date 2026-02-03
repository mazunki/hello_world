import glob
import numpy as np
import pandas as pd
import matplotlib.pyplot as plt
import matplotlib.ticker as mticker

BENCH_DIR = "benchmarks"
TARGETS = ["linux", "includeos"]
OPS = ["malloc", "touch", "free"]
COLORS = {
    "linux": "tab:orange",
    "includeos": "tab:blue",
}

# bands
P_OUT_LO, P_IN_LO, P_MED, P_IN_HI, P_OUT_HI = 10, 25, 50, 75, 90

def fmt_size(s):
    units = ["B", "KiB", "MiB", "GiB", "TiB"]
    v = float(s)
    i = 0
    while v >= 1024 and i < len(units) - 1:
        v /= 1024
        i += 1
    if i == 0:
        return f"{int(v)}{units[i]}"
    else:
        return f"{v:.0f}{units[i]}"

def load_target(target: str) -> pd.DataFrame:
    paths = glob.glob(f"{BENCH_DIR}/{target}-*.csv")
    if not paths:
        raise RuntimeError(f"No CSV files found for target={target}")
    dfs = [pd.read_csv(p, sep=",") for p in paths]
    df = pd.concat(dfs, ignore_index=True)

    df = df[["op", "size", "dt_ns"]].copy()
    df["size"] = pd.to_numeric(df["size"], errors="coerce")
    df["dt_ns"] = pd.to_numeric(df["dt_ns"], errors="coerce")
    df = df.dropna(subset=["op", "size", "dt_ns"])
    df["size"] = df["size"].astype(int)
    return df

BUCKETS = 16
def bucketify(x):
    if x <= 0:
        return -1
    e = x.bit_length() - 1        # floor(log2(x))
    base = 1 << e                 # 2^e
    sub = ((x - base) * BUCKETS) // base
    return e * BUCKETS + min(sub, BUCKETS-1)

def bucket_to_size(b):
    e, k = divmod(int(b), BUCKETS)
    base = 1 << e
    step = base / BUCKETS
    return base + (k + 0.5) * step


def summarize_by_size(df: pd.DataFrame) -> pd.DataFrame:
    def q(p):
        return lambda s: np.percentile(s.to_numpy(), p)

    out = (
        df.groupby("size")["dt_ns"]
          .agg(
              p10=q(P_OUT_LO),
              p25=q(P_IN_LO),
              p50=q(P_MED),
              p75=q(P_IN_HI),
              p90=q(P_OUT_HI),
              n="count",
          )
          .reset_index()
          .sort_values("size")
    )
    return out

all_df = {t: load_target(t) for t in TARGETS}

# overlay only sizes both targets have (makes comparisons fair/clean)
sizes_by_target = {t: set(all_df[t]["size"].unique()) for t in TARGETS}
common_sizes = sorted(set.intersection(*sizes_by_target.values()))
if not common_sizes:
    raise RuntimeError("No overlapping sizes between linux and includeos.")

def plot_op(ax, op: str):
    for target in TARGETS:
        color = COLORS[target]

        df_op = all_df[target]
        df_op = df_op[(df_op["op"] == op)].copy()
        df_op["size_bin"] = df_op["size"].map(bucketify)

        summ = (
            df_op.groupby("size_bin")["dt_ns"]
            .agg(
                p10=lambda s: np.percentile(s, 10),
                p25=lambda s: np.percentile(s, 25),
                p50=lambda s: np.percentile(s, 50),
                p75=lambda s: np.percentile(s, 75),
                p90=lambda s: np.percentile(s, 90),
                n="count",
            )
            .reset_index()
            .sort_values("size_bin")
        )

        # x = summ["size_bin"].to_numpy(dtype=float)
        x = summ["size_bin"].map(bucket_to_size).to_numpy()
        y10 = summ["p10"].to_numpy()
        y25 = summ["p25"].to_numpy()
        y50 = summ["p50"].to_numpy()
        y75 = summ["p75"].to_numpy()
        y90 = summ["p90"].to_numpy()

        # y50s = (pd.Series(y50)
        #     .rolling(window=10, center=True, min_periods=3)
        #     .median()
        #     .to_numpy())

        # outer band (p10–p90)
        ax.fill_between(x, y10, y90, color=color, alpha=0.12, linewidth=0)

        # inner band (p25–p75)
        ax.fill_between(x, y25, y75, color=color, alpha=0.25, linewidth=0, label=target)

        # median line
        ax.plot(x, y50, marker="o", color=color, markersize=3, linewidth=1.2)
        # ax.plot(x, y50s, marker="o", markersize=3, linewidth=1.2)

    ax.set_title(f"{op} latency percentiles by size")
    ax.set_ylabel("dt_ns")
    ax.set_xscale("log", base=2)
    ax.set_yscale("log")
    ax.grid(True, which="both", axis="y", alpha=0.3)

    ax.xaxis.set_major_locator(mticker.LogLocator(base=2, numticks=12))
    ax.xaxis.set_major_formatter(mticker.FuncFormatter(lambda v, _: fmt_size(v)))
    ax.set_xlabel("size")
    ax.legend()

fig, (ax_malloc, ax_touch, ax_free) = plt.subplots(1, 3, sharex=True, figsize=(11, 7))

plot_op(ax_malloc, "malloc")
plot_op(ax_touch, "touch")
plot_op(ax_free, "free")

plt.tight_layout()
plt.show()
