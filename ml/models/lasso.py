from ml.preprocessing import data_loader as dl
from ml.preprocessing import features as ft
from ml.preprocessing import dataset as ds
from ml.preprocessing import pipeline as pl
from ml.models.base_model import Model
from ml.eval import metrics as mt
from ml.models.error import ModelError
from ml.eval.reports import Report
from ml.models.scaler import StandardScaler
from ml.eval import hypertuning as ht
from ml import config as c
import numpy as np
import pandas as pd
import time


class Lasso(Model):

    def __init__(self,alpha: float = 1.0, max_iter: int = 1000, tol: float = 1e-4):
        self.alpha = alpha
        self.max_iter = max_iter
        self.tol = tol
        self.scaler = StandardScaler()
        super().__init__("Lasso Regression")
        self.bias = None
        self.weight = None
        self.is_fit = False
        self.loss_history = []






    def fit(self, X: np.ndarray, y:np.ndarray) -> None:

        X_s = self.scaler.fit_tranform(X)
        N,d  = X_s.shape

        self.weight = np.zeros(d)
        self.bias = np.mean(y)
        self.loss_history = []


        residual = y - self.bias - X_s @ self.weight
        Z = np.sum(X_s ** 2,axis=0) / N

        for iter in range(self.max_iter):

            old_weights = self.weight.copy()

            for j in range(d):
                if Z[j] == 0:
                    continue


                X_j = X_s[:,j]

                residual += X_j * self.weight[j]

                rho_j = (X_j.T @ residual) / N

                self.weight[j] = self.soft_threshold(rho_j,self.alpha) / Z[j]

                residual -= X_j * self.weight[j]

            bias_change = np.mean(residual)

            self.bias += bias_change
            residual -= bias_change


            J = (1 / (2 *N) )* np.sum(residual**2) + self.alpha * np.sum(np.abs(self.weight))

            self.loss_history.append(float(J))


            delta = np.max(np.abs(self.weight - old_weights))

            if delta < self.tol:
                break

        self.is_fit = True



    def predict(self, X: np.ndarray) -> np.ndarray:
        if not self.is_fit:
            raise ModelError("Lasso Regression","Model is not fit")

        X_s = self.scaler.transform(X)

        return X_s @ self.weight + self.bias




    @staticmethod
    def soft_threshold(rho: float, alpha: float) -> float:


        if rho > alpha:
            return rho - alpha

        if rho < -alpha:
            return rho + alpha

        return 0.0

if __name__== "__main__":

    files = dl.find_traffic_files("data")
    traffic = dl.load_traffic(files[0])

    pipeline = pl.Pipeline()

    data = pipeline.preprocess_data(traffic, c.TARGET_COLUMN)

    train,val,test = ds.splitting_by_order(data)

    X_train, y_train = ft.extract_features_target(train,c.FEATURE_COLUMNS,c.TARGET_COLUMN)

    X_val, y_val = ft.extract_features_target(val,c.FEATURE_COLUMNS,c.TARGET_COLUMN)

    param_grid = {"alpha": [0.001,0.005,0.01,0.05,0.1,0.5,1.0]}

    results = ht.grid_search(Lasso, param_grid, X_train, y_train, X_val, y_val)

    best = ht.best_result(results, metric="MAE")

    report = Report("Lasso Regression")
    report.print_tuning(results,best)
    report.plot_tuning_results(results,param_name="alpha",metric="MAE")

