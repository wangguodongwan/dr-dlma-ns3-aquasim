"""A neighbor's actions, rewards and training schedule cannot change a local policy."""
import sys
from pathlib import Path
import numpy as np
import torch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))

from algo.distributed import LocalAgent
from algo.model import Config


def exercise(neighbor):
    a = LocalAgent(42, Config(), 5)
    other = LocalAgent(1051, Config(), 3) if neighbor else None
    actions = []
    for i in range(650):
        if other:
            x = other.decide(i)
            other.feedback(i,x,-2 if i%2 else 2)
        decision = a.decide(i)
        actions.append(decision)
        sent = i>=10 and actions[i-10]
        a.feedback(i,decision,(1 if sent else 2)*(-1 if i%3 else 1))
    assert a.agent.updates == 449
    if other:
        assert a.control is not other.control and a.agent.optimizer is not other.agent.optimizer
        assert a.replay.lag == 10 and other.replay.lag == 6
        assert not np.shares_memory(a.replay.states,other.replay.states)
    return actions,a.agent.net.state_dict()


if __name__=="__main__":
    torch.set_num_threads(1)
    x,w = exercise(False)
    y,v = exercise(True)
    assert x==y and all(torch.equal(w[k],v[k]) for k in w)
    print("PASS 650 identical local decisions, 449 updates and identical weights with/without a neighbor")
