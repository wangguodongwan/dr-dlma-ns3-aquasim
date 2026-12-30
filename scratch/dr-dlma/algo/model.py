"""DR-DQN for local action/observation histories. No simulator inputs."""
from copy import deepcopy
from dataclasses import asdict, dataclass
import math

import numpy as np
import torch
from torch import nn


@dataclass(frozen=True)
class Config:
    history: int = 30
    width: int = 64
    gamma: float = .95
    batch: int = 32
    capacity: int = 500
    target: int = 200
    warmup: int = 201
    eps_start: float = .1
    eps_min: float = .001
    decay: float = .996
    lr: float = .01
    rms_alpha: float = .9
    rms_eps: float = 1e-7
    window: int = 2000
    threshold: float = .05
    retrain_eps: float = .1

    @property
    def dim(self):
        return self.history * 2

    def metadata(self):
        return dict(asdict(self), input_size=self.dim, hidden_layers=6, residual_blocks=2,
                    activation="relu", init="xavier_normal", optimizer="RMSprop", actions=2)


class QNet(nn.Module):
    """Eight layers counting input, six hidden layers and two-action output."""
    def __init__(self, dim=60, width=64):
        super().__init__()
        sizes = [dim] + [width] * 6 + [2]
        self.layers = nn.ModuleList(nn.Linear(a, b) for a, b in zip(sizes, sizes[1:]))
        for layer in self.layers:
            nn.init.xavier_normal_(layer.weight)
            nn.init.zeros_(layer.bias)

    def forward(self, x):
        a, b, c, d, e, f, out = self.layers
        x = b(a(x).relu()).relu()
        x = x + d(c(x).relu()).relu()
        x = x + f(e(x).relu()).relu()
        return out(x)


class Learner:
    def __init__(self, cfg):
        self.cfg = cfg
        self.net = QNet(cfg.dim, cfg.width)
        self.target = deepcopy(self.net).requires_grad_(False)
        self.optimizer = torch.optim.RMSprop(self.net.parameters(), lr=cfg.lr,
                                              alpha=cfg.rms_alpha, eps=cfg.rms_eps)
        self.epsilon = cfg.eps_start
        self.updates = 0
        self.loss = None
        self.cache = {}

    def restart(self):
        self.epsilon = max(self.epsilon, self.cfg.retrain_eps)
        self.cache.clear()

    @torch.no_grad()
    def act(self, state, active):
        # The strict preset continues epsilon exploration during a Nimble pause.
        self.epsilon = max(self.cfg.eps_min, self.epsilon * self.cfg.decay)
        if np.random.random() < self.epsilon:
            return int(np.random.randint(2))
        key = None if active else state.tobytes()
        if key in self.cache:
            return self.cache[key]
        action = int(self.net(torch.as_tensor(state)).argmax())
        if key is not None and len(self.cache) < 2048:
            self.cache[key] = action
        return action

    def fit(self, states, actions, rewards, following):
        self.cache.clear()
        if self.updates % self.cfg.target == 0:
            self.target.load_state_dict(self.net.state_dict())
        q = self.net(torch.as_tensor(states))
        with torch.no_grad():
            best = self.target(torch.as_tensor(following)).amax(1)
            target = torch.as_tensor(rewards) + self.cfg.gamma * best
        pred = q[torch.arange(len(actions)), actions]
        loss = .5 * (pred - target).square().mean()
        self.loss = loss.item()
        if not math.isfinite(self.loss):
            raise FloatingPointError(self.updates)
        self.optimizer.zero_grad(set_to_none=True)
        loss.backward()
        self.optimizer.step()
        self.updates += 1


class Replay:
    """Judicious replay. Guard the absolute decision/feedback slots across wraps."""
    def __init__(self, lag, cfg):
        if not 0 <= lag < cfg.capacity:
            raise ValueError("Replay capacity must exceed 2D")
        self.lag = lag
        self.count = 0
        self.capacity = cfg.capacity
        self.batch = cfg.batch
        self.slots = np.full(cfg.capacity, -1, np.int64)
        self.states = np.zeros((cfg.capacity, cfg.dim), np.float32)
        self.actions = np.zeros(cfg.capacity, np.int64)
        self.rewards = np.zeros(cfg.capacity, np.float32)
        self.following = np.zeros_like(self.states)

    def push(self, slot, state, action, reward, following):
        k = self.count % self.capacity
        if self.count and self.slots[k - 1] + 1 != slot:
            raise ValueError("Discontinuous history, reset the link after a delay change")
        self.slots[k] = slot
        self.states[k] = state
        self.actions[k] = action
        self.rewards[k] = reward
        self.following[k] = following
        self.count += 1

    def sample(self):
        start = max(0, self.count - self.capacity)
        ids = np.random.randint(start, self.count - self.lag, self.batch)
        i, j = ids % self.capacity, (ids + self.lag) % self.capacity
        if not np.all(self.slots[j] == self.slots[i] + self.lag):
            raise RuntimeError("Stale or non-causal replay pair")
        return self.states[i], self.actions[i], self.rewards[j], self.following[j]
