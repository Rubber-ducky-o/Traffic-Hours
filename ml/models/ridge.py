from ml.preprocessing import data_loader as dl
from ml.preprocessing import features as ft
from ml.preprocessing import dataset as ds
from ml.preprocessing import pipeline as pl
from ml.models.base_model import Model
from ml.eval import metrics as mt
from ml.models.error import ModelError
from ml.eval.reports import Report
from ml.models.scaler import StandardScaler
from ml import config as c
from ml.eval import hypertuning as ht
import numpy as np
import pandas as pd
import time

class Ridge(Model):

    def __init__(self,alpha: float = 1.0):
        super().__init__("Ridge Regression")
        self.alpha = alpha
        self.bias = None
        self.weight = None
        self.is_fit = False
        self.scaler = StandardScaler()


    def fit(self, X:np.ndarray, y: np.ndarray) -> None:
        X_s = self.scaler.fit_tranform(X)
        _,self.bias,self.weight = self.ridge_eqn(X_s,y,self.alpha)
        self.is_fit = True

    def predict(self,X: np.ndarray) -> np.ndarray:
        if not self.is_fit:
            raise ModelError("Ridge Regression","Model is not fit to predict")

        X_s = self.scaler.transform(X)

        return X_s @ self.weight + self.bias


    @staticmethod
    def ridge_eqn(X: np.ndarray, y: np.ndarray, alpha: float) -> tuple[np.ndarray,float,np.ndarray]:
        ones = np.ones((X.shape[0],1))
        X_b = np.hstack([ones,X])
        I_m = np.eye(X_b.shape[1])
        I_m[0,0] = 0

        if not np.isfinite(alpha) or alpha <= 0:
            raise ModelError("Ridge Regression","Alpha value is less than 0")

        A = X_b.T @ X_b + alpha * I_m
        B = X_b.T @ y

        theta = np.linalg.solve(A,B)

        bias = theta[0]
        w = theta[1:]

        return theta, bias, w


if __name__== "__main__":

    files = dl.find_traffic_files("data")
    traffic = dl.load_traffic(files[0])

    pipeline = pl.Pipeline()

    data = pipeline.preprocess_data(traffic, c.TARGET_COLUMN)

    train,val,test = ds.splitting_by_order(data)

    X_train, y_train = ft.extract_features_target(train,c.FEATURE_COLUMNS,c.TARGET_COLUMN)

    X_val, y_val = ft.extract_features_target(val,c.FEATURE_COLUMNS,c.TARGET_COLUMN)
    param_grid = {
        "alpha" : [0.1,1.0,10.0,100.0,1000.0,10000.0]
    }

    results = ht.grid_search(Ridge,param_grid,X_train,y_train,X_val,y_val)
    best = ht.best_result(results,metric="MAE")

    report = Report("Ridge Regression")
    report.print_tuning(results,best)
    report.plot_tuning_results(results,param_name="alpha",metric="MAE")


