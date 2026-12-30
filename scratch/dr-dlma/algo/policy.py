"""Causal feedback controller. AP counters and competing schedules never enter it."""
from collections import deque

import numpy as np

from .model import Config, Learner, Replay


class Nimble:
    def __init__(self, cfg):
        self.cfg = cfg
        self.active = True
        self.baseline = 0.
        self.history = deque(maxlen=cfg.window)

    def observe(self, avg, agent):
        if not self.active:
            if abs(avg - self.baseline) > self.cfg.threshold * self.baseline:
                self.active = True
                self.history.clear()
                agent.restart()
                return "resume"
            return None
        self.history.append(avg)
        if len(self.history) == self.cfg.window:
            old = self.history[0]
            if old > 0 and abs(avg - old) < self.cfg.threshold * old:
                self.active = False
                self.baseline = avg
                return "pause"
        return None


class Controller:
    def __init__(self, cfg=Config(), lag=10):
        self.cfg = cfg
        self.agent = Learner(cfg)
        self.control = Nimble(cfg)
        self.events = []
        self.reset_link(lag)

    def reset_link(self, lag):
        self.lag = lag
        self.replay = Replay(lag, self.cfg)
        self.state = np.zeros(self.cfg.dim, np.float32)
        self.pending = deque()
        self.history = deque()
        self.successes = 0

    def act(self, t):
        action = self.agent.act(self.state, self.control.active)
        self.pending.append((t, action))
        return action

    def receive(self, t, action, obs):
        if obs not in (1, -1, 2, -2) or self.pending[-1] != (t, action):
            raise ValueError((t, action, obs))
        c = self.cfg
        reward = 0
        blocked = False
        if len(self.pending) > self.lag:
            i, requested = self.pending.popleft()
            if t - i != self.lag:
                raise ValueError((t, i, obs))
            # The bridge encodes actual transmission. Half duplex can deny a request.
            sent = int(abs(obs) == 1)
            if sent and not requested:
                raise ValueError("Unexpected transmission")
            blocked = requested and not sent
            reward = int(obs > 0)
            nxt = np.empty_like(self.state)
            nxt[:-2] = self.state[2:]
            nxt[-2:] = sent, obs
            # Record decision t and reward arriving at t. Replay pairs them at sample time.
            self.replay.push(t, self.state, action, reward, nxt)
            self.state = nxt
        updated = (t >= c.warmup and self.control.active and self.replay.count > self.lag)
        if updated:
            self.agent.fit(*self.replay.sample())
        self.history.append(reward)
        self.successes += reward
        if len(self.history) > c.window:
            self.successes -= self.history.popleft()
        if len(self.history) == c.window:
            avg = self.successes / c.window
            event = self.control.observe(avg, self.agent)
            if event:
                self.events.append(dict(slot=t, event=event, average=avg, epsilon=self.agent.epsilon,
                                        updates=self.agent.updates))
        return reward, updated, bool(blocked)
