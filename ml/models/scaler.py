import numpy as np
from ml.models.error import ModelError


class StandardScaler:

    def __init__(self,mean = None, std = None):
        self.mean = mean
        self.std = std
        self.is_fit = False

    def fit(self,X : np.ndarray) -> None:
        if X.ndim != 2:
            raise ModelError("StandardScaler","Input must be two-dimensional")

        if X.size == 0:
            raise ModelError("StandardScaler","Input is empty")

        if not np.isfinite(X).all():
            raise ModelError("StandardScaler","Input contains invalid values")



        self.mean = np.mean(X,axis=0)
        self.std = np.std(X,axis=0)

        constant = np.ptp(X,axis=0) == 0

        self.mean[constant] = X[0,constant]
        self.std[constant | (self.std == 0)] = 1.0

        self.is_fit = True

    def transform(self,X: np.ndarray) -> np.ndarray:

        if not self.is_fit:
            raise ModelError("StandardScaler","Scaler has not been fitted")

        if X.ndim != 2:
            raise ModelError("StandardScaler","Input must be two-dimensional")

        if not np.isfinite(X).all():
            raise ModelError("StandardScaler","Input contains invalid values")

        Z = (X - self.mean) / self.std

        return Z


    def fit_tranform(self, X: np.ndarray) -> np.ndarray:

        self.fit(X)

        return self.transform(X)











