import numpy as np
from abc import ABC, abstractmethod
from ml.eval import reports as r

class Model(ABC):

    def __init__(self,model_name):
        self.model_name = model_name
        self.report = r.Report(model_name)

    @abstractmethod
    def fit(self,X: np.ndarray,y: np.ndarray) -> None:
        pass

    @abstractmethod
    def predict(self,X: np.ndarray) -> np.ndarray:
        pass






