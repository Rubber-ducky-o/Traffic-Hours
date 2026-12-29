from ml.preprocessing import data_loader as dl
from ml.preprocessing import data_cleaning as dc
from ml.preprocessing import features as ft
from ml.preprocessing import dataset as ds
from ml.models import error as err

import numpy as np
import pandas as pd

class MetricsError(Exception):
    def __init__(self, TOM: str = None,TOE: str = None):
        self.TOM = TOM
        self.TOE =TOE
        super().__init__(f"Metric {TOM} raised Error : {TOE}")


def validate_inputs(model: str,y_true:np.ndarray,y_hat: np.ndarray) -> None:

    if (y_true.shape != y_hat.shape):
        raise MetricsError(model,"different shape")

    if (y_true.ndim != 1 or y_hat.ndim != 1):
        raise MetricsError(model,"Both  arrays must be one-dimensional")

    if (y_true.size == 0 or y_hat.size == 0):
        raise MetricsError(model,"Array is empty")

    if not np.isfinite(y_true).all() or not np.isfinite(y_hat).all():
        raise MetricsError(model,"Invalid Metrics")

    return None

def MAE(y_true: np.ndarray, y_hat: np.ndarray) -> float:

    validate_inputs("MAE",y_true,y_hat)

    N = len(y_true)

    mae = float((1/N) * np.sum(np.abs(y_true - y_hat)))

    return mae


def MSE(y_true: np.ndarray,y_hat: np.ndarray) -> float:

    validate_inputs("MSE",y_true,y_hat)

    N = len(y_true)

    mse = float((1/N) * np.sum(np.square(y_true - y_hat)))

    return mse


def RMSE(y_true: np.ndarray,y_hat: np.ndarray) -> float:

    validate_inputs("RSME",y_true,y_hat)

    return np.sqrt(MSE(y_true,y_hat))

def evalute_reg(y_true: np.ndarray,y_pred: np.ndarray) -> dict[str,float]:

    keys = ["MAE","MSE","RMSE"]
    data = dict.fromkeys(keys)

    data["MAE"] = MAE(y_true,y_pred)
    data["MSE"] = MSE(y_true,y_pred)
    data["RMSE"] = RMSE(y_true,y_pred)

    return data


if __name__=="__main__":
    y_true = np.array([10.0,20.0,30.0])
    y_hat = np.array([10.0,20.0,30.0])

    print("Actual:",y_true)
    print("Predictions:",y_hat)

    print("MAE:",MAE(y_true,y_hat))
    print("MSE:",MSE(y_true,y_hat))
    print("RMSE:",RMSE(y_true,y_hat))

    y_true = np.array([50.0,45.0,35.0])
    y_hat = np.array([65.0,60.0,55.0])

    print("Actual:",y_true)
    print("Predictions:",y_hat)

    print("MAE:",MAE(y_true,y_hat))
    print("MSE:",MSE(y_true,y_hat))
    print("RMSE:",RMSE(y_true,y_hat))

