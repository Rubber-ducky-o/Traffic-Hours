from ml.preprocessing import data_loader as dl
from ml.preprocessing import features as ft
from ml.preprocessing import dataset as ds
from ml.preprocessing import pipeline as pl
from ml.models.base_model import Model
from ml.eval import metrics as mt
from ml.models.error import ModelError
from ml.eval.reports import Report
from ml import config as c
import numpy as np
import pandas as pd
import time

class LinearRegressionModel(Model):

    def __init__(self,model_name: str = "Linear Regression",bias: float | None = None, w: np.ndarray | None= None):
        super().__init__(model_name)
        self.bias = bias
        self.weight = w
        self.is_fit = False

    def fit(self, X: np.ndarray, y: np.ndarray) -> None:
        theta, bias, w = least_sqr(X,y)
        self.bias = bias
        self.weight = w
        self.is_fit = True
        return


    def predict(self, X: np.ndarray) -> np.ndarray:
        if not self.is_fit:
           raise ModelError(self.model_name,"Data has not be fit")
        y_hat = X @ self.weight + self.bias
        return y_hat



def least_sqr(X: np.ndarray, y: np.ndarray) -> tuple[np.ndarray,float,np.ndarray]:
    ones = np.ones((X.shape[0],1))
    X_b = np.hstack([ones,X])
    L_p = np.linalg.lstsq(X_b,y,rcond=None)

    theta = L_p[0]
    bias = theta[0]
    w = theta[1:]

    return theta,bias,w


def normal_eqn(X: np.ndarray,y: np.ndarray) -> tuple:
    ones = np.ones((X.shape[0],1))
    X_b = np.hstack([ones,X])

    theta = np.linalg.pinv(X_b.T @ X_b) @ X_b.T @ y

    bias = theta[0]
    w = theta[1:]

    return theta, bias, w



if __name__ == "__main__":

    files = dl.find_traffic_files("data")
    traffic = dl.load_traffic(files[0])

    pipeline = pl.Pipeline()
    data = pipeline.preprocess_data(traffic,c.TARGET_COLUMN)

    train, val, test = ds.splitting_by_order(data)


    X_train,y_train = ft.extract_features_target(train,c.FEATURE_COLUMNS,c.TARGET_COLUMN)

    X_val,y_val = ft.extract_features_target(val,c.FEATURE_COLUMNS,c.TARGET_COLUMN)

    model = LinearRegressionModel()

    start = time.perf_counter()

    model.fit(X_train,y_train)

    training_time = time.perf_counter() - start

    start = time.perf_counter()

    y_val_pred = model.predict(X_val)

    inference_time = time.perf_counter() - start

    y_train_pred = model.predict(X_train)

    training_result = mt.evalute_reg(y_train,y_train_pred)
    validation_result = mt.evalute_reg(y_val,y_val_pred)

    report = Report(model.model_name)
    report.print_results(training_result,validation_result)

    print(f"Training time: {training_time:.4f} s")
    print(f"Inference time: {inference_time * 1000:.4f} ms")

    report.plot_train_vs_validation(training_result,validation_result)

    station_id = 715898

    station_data = val[val["station_id"] == station_id].sort_values("timestamp")
    X_station,y_station = ft.extract_features_target(station_data,c.FEATURE_COLUMNS,c.TARGET_COLUMN)

    station_pred = model.predict(X_station)

    timestamps = (station_data["timestamp"] + pd.Timedelta(minutes=15)).to_numpy()

    report.plot_actual_vs_predicted(timestamps,y_station,station_pred)

    report.plot_residual_histogram(y_val,y_val_pred)
    report.plot_prediction_scatter(y_val,y_val_pred)

    importance = np.abs(model.weight * X_train.std(axis=0))

    report.plot_feature_importance(c.FEATURE_COLUMNS,importance)
