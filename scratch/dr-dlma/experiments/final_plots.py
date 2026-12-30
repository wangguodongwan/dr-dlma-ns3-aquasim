"""Plots from validated simulation measurements only."""
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

BLUE, ORANGE, GREEN, INK = "#126698","#d0662f","#008673","#17334d"
MODES = ("dual","single")
METHODS = ("nimble","continuous")
DYN = ("9a","9b","9c")


def draw(out,data,summary,pairs):
    plt.rcParams.update({"font.family":"DejaVu Sans","font.size":10,"axes.labelcolor":INK,
                         "axes.edgecolor":"#859aac","text.color":INK,"axes.titleweight":"bold",
                         "axes.spines.top":False,"axes.spines.right":False})
    n,ns=data[0]["slots"],summary[0]["seeds"]
    def pick(fig,m,method="nimble"):
        return next(s for s in summary if (s["fig"],s["mode"],s["method"])==(fig,m,method))

    def finish(fig,axes,num,title,note):
        for ax in axes.flat:
            ax.set_axisbelow(True)
            ax.grid(axis="y",color="#dbe4eb",lw=.7)
            ax.tick_params(length=3,colors=INK)
        fig.suptitle(f"Fig. {num}    |    "+title,fontsize=16,weight="bold",y=.975)
        fig.text(.5,.024, f"{ns} seed{'s' if ns>1 else ''}    /    {n:,} slots    /    "+note,
                 ha="center",color="#47667e",fontsize=9)
        fig.savefig(out/f"fig{num}.png",dpi=175)
        plt.close(fig)

    def bars(ax,x,values,i,color,label,fmt=".3f"):
        pos = x+(.19 if i else -.19)
        b=ax.bar(pos,values,.35,color=color,label=label)
        if fmt:
            ax.bar_label(b,fmt=lambda v:format(v,fmt),padding=3,fontsize=8)
        ax.margins(y=.21)

    fig,axes=plt.subplots(1,2,figsize=(12,5),gridspec_kw={"width_ratios":[1.75,1]})
    fig.subplots_adjust(left=.07,right=.98,top=.77,bottom=.17,wspace=.22)
    for i,m in enumerate(MODES):
        r=pick("6",m)
        bars(axes[0],np.arange(9),[r[f"node_{j}"] for j in range(1,10)],i,
             [BLUE,ORANGE][i],m.title(),None)
        bars(axes[1],np.arange(2),[r["jain"],r["jain_all"]],i,[BLUE,ORANGE][i],m.title())
    axes[0].set_xticks(range(9),["DR 1","DR 2","DR 3","DR 4","DR 5","A 1","A 2","T 1","T 2"])
    axes[0].set_title("Throughput by transmitter",loc="left")
    axes[0].set_ylabel("Packets / slot")
    axes[1].set_xticks([0,1],["Five DR agents","All nine sources"])
    axes[1].set_title("Jain fairness index",loc="left")
    axes[1].set_ylim(0,1.12)
    fig.legend(*axes[0].get_legend_handles_labels(),ncol=2,loc="upper center",
               bbox_to_anchor=(.5,.913),frameon=False)
    finish(fig,axes,6,"Distributed access in a heterogeneous network",
           "A = ALOHA, T = TDMA. Fairness is computed per seed before averaging.")

    fig,axes=plt.subplots(1,4,figsize=(13,4.8))
    fig.subplots_adjust(left=.055,right=.986,top=.75,bottom=.17,wspace=.34)
    for ax,(field,scale,unit,fmt) in zip(axes,[("total",1,"Packets / slot",".3f"),
            ("delay_s",1,"DATA to AP ACK (s)",".2f"), ("energy_j",.001,"Network energy (kJ)",".1f"),
            ("j_per_success",1,"J / success",".2f")]):
        for i,(m,label) in enumerate([("nimble","DR-DLMA"),("sfama","Slotted FAMA")]):
            vals=[pick("7",mode,m)[field]*scale for mode in MODES]
            bars(ax,np.arange(2),vals,i,[BLUE,ORANGE][i],label,fmt)
        ax.set_title(unit,loc="left")
        ax.set_xticks([0,1],["Dual","Single"])
    fig.legend(*axes[0].get_legend_handles_labels(),ncol=2,loc="upper center",
               bbox_to_anchor=(.5,.906),frameon=False)
    finish(fig,axes,7,"Four senders on identical acoustic links",
           "Full horizon, one second per reference slot. Delay excludes contention before DATA.")

    fig,axes=plt.subplots(3,2,figsize=(12,9.5),sharex=True,sharey=True)
    fig.subplots_adjust(left=.075,right=.98,top=.86,bottom=.105,hspace=.32,wspace=.10)
    for i,f in enumerate(DYN):
        for j,mode in enumerate(MODES):
            ax=axes[i,j]
            for method,col in zip(("continuous","nimble"),(ORANGE,BLUE)):
                runs=[r for r in data if (r["fig"],r["mode"],r["method"])==(f,mode,method)]
                y=np.array([[b["total"] for b in r["bins"]] for r in runs])
                x=(np.arange(y.shape[1])+.5)*n/y.shape[1]/1000
                ax.plot(x,y.mean(0),color=col,lw=1.7,label=method.title())
            for k,e in enumerate(runs[0]["changes"]):
                ax.axvline(e["slot"]/1000,color=INK,ls="--",lw=1,label="Change" if not k else None)
            ax.set_title(f"({f[1]})  "+["Movement","TDMA mask","Departure and arrival"][i]+
                         "   /   "+mode.title(),loc="left")
            ax.set_xlim(0,n/1000)
            ax.set_ylim(0,1.04)
            if not j: ax.set_ylabel("Packets / slot")
            if i==2: ax.set_xlabel("Elapsed slots (thousands)")
    fig.legend(*axes[0,0].get_legend_handles_labels(),ncol=3,loc="upper center",
               bbox_to_anchor=(.5,.936),frameon=False)
    finish(fig,axes,9,"Adaptation under changing network conditions",
           f"Non-overlapping {n//len(runs[0]['bins'])}-slot bins include all ranging intervals.")

    fig,axes=plt.subplots(1,2,figsize=(12,5.3))
    fig.subplots_adjust(left=.07,right=.98,top=.76,bottom=.21,wspace=.22)
    for ax,field,unit,scale in [(axes[0],"","Gradient updates (thousands)",.001),
                                 (axes[1],"_j","Network energy (kJ)",.001)]:
        for i,method in enumerate(METHODS):
            bars(ax,np.arange(len(pairs)),[r[method+field]*scale for r in pairs],i,
                 [BLUE,ORANGE][i],method.title(),".1f" if not field else ".0f")
        ax.set_title(unit,loc="left")
        ax.set_xticks(range(6),[r["fig"]+"\n"+r["mode"].title() for r in pairs])
    fig.legend(*axes[0].get_legend_handles_labels(),ncol=2,loc="upper center",
               bbox_to_anchor=(.5,.912),frameon=False)
    finish(fig,axes,10,"Nimble versus continuous training",
           "Energy measures the acoustic devices. CPU and GPU energy are excluded.")
