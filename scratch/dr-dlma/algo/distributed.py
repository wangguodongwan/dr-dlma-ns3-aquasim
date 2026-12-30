"""Each station has its own network, target, optimizer, replay and random stream."""
import numpy as np
import torch
from .policy import Controller


class AlwaysTrain:
    active = True

    def observe(self, avg, agent):
        return None


class LocalAgent(Controller):
    def __init__(self, seed, cfg, delay, continuous=False):
        self.seed = seed
        self.rng = np.random.MT19937(seed)
        with torch.random.fork_rng(devices=[]):
            torch.manual_seed(seed)
            super().__init__(cfg, 2 * delay)
        if continuous:
            self.control = AlwaysTrain()
        self.blocked = 0

    def decide(self, slot):
        # The original policy uses NumPy's module-level random API. Select a
        # private generator for each call in this single-threaded ns-3 worker.
        np.random.set_bit_generator(self.rng)
        return self.act(slot)

    def feedback(self, slot, action, obs):
        np.random.set_bit_generator(self.rng)
        before = len(self.events)
        _, _, blocked = self.receive(slot, action, int(obs))
        self.blocked += blocked
        if len(self.events) > before:
            return self.events[-1]["event"]
        return None
