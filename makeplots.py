import pandas as pd
import glob
import matplotlib.pyplot as plt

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


files = glob.glob("benchmarks/*.csv")

dfs = []
for f in files:
    system = "linux" if "linux" in f else "includeos"
    dfs.append(pd.read_csv(f, sep=";").assign(system=system))

df = pd.concat(dfs, ignore_index=True)
df = df.sort_values(["system", "alloc_count"])

g = df.groupby(["system", "alloc_count"])
# df["t_total_ns"] = df["t_alloc_ns"] + df["t_use_ns"]
df["t_total_ns"] = df["t_clear"] + df["t_reserve"] + df["t_push"]

summary = g["t_total_ns"].quantile([0.0, 0.1, 0.5, 0.9, 1.0]).unstack()
summary = summary.rename(columns={
    0.1: "p10",
    0.5: "median",
    0.9: "p90",
    1.0: "p100",
})

plt.figure(figsize=(18, 8))

# consistent colours per system
colors = {
    "includeos": "#1f77b4",  # blue
    "linux":     "#ff7f0e",  # orange
}

for sys, d in summary.groupby(level=0):
    dd = d.droplevel(0)          # index -> alloc_count
    x = dd.index
    color = colors[sys]

    # scatter: individual samples for this system only
    df_sys = df[df["system"] == sys]
    plt.scatter(
        df_sys["alloc_count"],
        df_sys["t_push"],
        s=2,
        alpha=0.15,
        color=color,
        label=None,
    )

    # median line
    plt.plot(
        x,
        dd["median"],
        color=color,
        linewidth=2,
        label=f"{sys} median",
    )

    # p10–p90 band
    plt.fill_between(
        x,
        dd["p10"],
        dd["p90"],
        color=color,
        alpha=0.25,
        label=f"{sys} p10–p90",
    )

    # p90–p100 band (tail)
    plt.fill_between(
        x,
        dd["p90"],
        dd["p100"],
        color=color,
        alpha=0.12,
        label=f"{sys} p90–p100",
    )

plt.xscale("log", base=2)
plt.yscale("log")
plt.xlabel("allocation size")
plt.ylabel("clear+reserve+push time (ns)")

sizes = summary.index.get_level_values("alloc_count").unique()
plt.xticks(
    ticks=sizes,
    labels=[fmt_size(s) for s in sizes],
)

plt.title("single buddy, single vector")
plt.legend()
plt.tight_layout()
# plt.show()
plt.savefig("test.png")

