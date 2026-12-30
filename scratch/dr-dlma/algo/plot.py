"""Plots use successful ACK broadcasts recorded at the AP."""
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
from matplotlib.ticker import StrMethodFormatter

COLORS = {"total": "#163d76", "dr": "#078576", "tdma": "#c36317", "aloha": "#8756ac"}


def rolling(values, size):
    cs = np.cumsum(np.r_[0., values])
    return (cs[size:] - cs[:-size]) / size


def style(ax):
    ax.spines[["top", "right", "left"]].set_visible(False)
    ax.spines["bottom"].set_color("#bcc6d0")
    ax.grid(axis="y", color="#dce3ec", lw=.7)
    ax.tick_params(length=0, pad=8, colors="#465974")
    ax.xaxis.set_major_formatter(StrMethodFormatter("{x:,.0f}"))
    ax.set_ylim(-.035, 1.075)
    ax.set_yticks(np.arange(0, 1.01, .2))
    ax.set_ylabel("Delivered packets / slot")
    ax.set_xlabel("Training slot", labelpad=10)


def plot_run(folder, result, targets):
    fig, ax = plt.subplots(figsize=(10, 5.3), layout="constrained")
    style(ax)
    n, window = len(targets), result["window"]
    x = np.arange(window, n+1)
    ax.set_xlim(0, max(n, 2))
    title = result["scenario"].replace("fig5", "Fig. 5(") + ")"
    ax.set_title(f"{title}    X = {result['used']}    q = {result['aloha_q']:g}    "
                 f"{result['channel_mode'].upper()}    |    {window:,}-slot moving average",
                 loc="left", weight="bold", pad=16)
    for i, role in enumerate(result["roles"], 1):
        ax.plot(x, rolling(targets == i, window), lw=1.6, color=COLORS[role], label=role.upper())
    ax.plot(x, rolling(targets > 0, window), color=COLORS["total"], lw=2.2, label="Total")
    ax.axhline(result["theory"], color="#6c7282", ls="--", lw=1.2, label="Ideal bound")
    for event in result["events"][:12]:
        ax.axvline(event["slot"]+1, color="#6c7282", alpha=.55, lw=.85, ls=":")
    ax.legend(loc="lower center", bbox_to_anchor=(.5, -.3), ncol=5, frameon=False)
    fig.savefig(folder / "convergence.png", dpi=160)
    plt.close(fig)
