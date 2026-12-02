import numpy as np


class FullyConnectedLayer:
    def __init__(self, input_size: int, output_size: int):
        self.X = input_size
        self.Y = output_size
        self.x = np.zeros(self.X, dtype=np.float32)
        self.u = np.zeros(self.Y, dtype=np.float32)
        self.y = np.zeros(self.Y, dtype=np.float32)
        self.w = np.zeros((self.Y, self.X), dtype=np.float32)
        self.b = np.zeros(self.Y, dtype=np.float32)

    def forward(self):
        for i in range(self.Y):
            self.u[i] = sum(
                self.x[j] * self.w[i, j]
                for j in range(self.X)
            ) + self.b[i]
            self.y[i] = sigmoid(self.u[i])
