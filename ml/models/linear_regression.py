from ml.preprocessing import data_loader as dl
from ml.preprocessing import data_cleaning as dc
from ml.preprocessing import features as ft
from ml.preprocessing import dataset as ds
from ml.eval import metrics as mt
from . import error as err
import numpy as np
import pandas as pd


def normal_eqn(X: np.ndarray,y: np.ndarray) -> tuple:
    ones = np.ones((X.shape[0],1))
    X_b = np.hstack([ones,X])

    theta = np.linalg.pinv(X_b.T @ X_b) @ X_b.T @ y

    bias = theta[0]
    w = theta[1:]

    return theta, bias, w


def predict(X: np.ndarray,w:np.ndarray,bias:float) -> np.ndarray:
    y_hat = X @ w + bias
    return y_hat


if __name__ == "__main__":
    X = np.array([[1],[2],[3],[4]])
    y = np.array([3,5,7,9])

    theta, bias, w= normal_eqn(X,y)

    print("Theta:",theta)
    print("Bias:",bias)
    print("W:",w)
    print("Predictions:",predict(X,w,bias))

    files = dl.find_traffic_files("data")
    traffic = dl.load_traffic(files[0])
    filtered = dc.filter_lane_types(traffic,["ML"])
    filtered = dc.convert_timestamps(filtered)
    sorted_traffic = dc.sort_traffic(filtered)
    featured = ft.add_time_features(sorted_traffic)
    featured = ft.add_cyclicial_features(featured)
    featured = ft.add_speed_lag(featured,[1,2,3,6,12])
    featured = ft.rolling_features(featured,[3,6,12])
    featured = ft.add_speed_targets(featured,[1,3,6,12])
    prepared = ds.prepare_dataset(featured,"target_speed_15min")

    features = ["Avg Speed",
                "Total Flow",
                "Avg Occupancy",
                "time_sin",
                "time_cos",
                "day_sin",
                "day_cos",
                "speed_lag_1",
                "speed_lag_2",
                "speed_lag_3",
                "speed_lag_6",
                "speed_lag_12",

                "speed_rolling_mean_3",
                "speed_rolling_mean_6",
                "speed_rolling_mean_12",

                "speed_rolling_std_3",
                "speed_rolling_std_6",
                "speed_rolling_std_12",

                "speed_rolling_min_3",
                "speed_rolling_min_6",
                "speed_rolling_min_12",

                "speed_rolling_max_3",
                "speed_rolling_max_6",
                "speed_rolling_max_12",

                ]

    target = "target_speed_15min"
    train, val, test = ds.splitting_by_order(prepared)

    X_train,y_train = ft.extract_features_target(train,features,target)

    X_val,y_val = ft.extract_features_target(val,features,target)


    theta, bias ,w = normal_eqn(X_train,y_train)

    y_hat = predict(X_val,w,bias)

    print("Linear Regression - 15-minute forcast")
    print("Training observations:",len(X_train))
    print("Validation observations:",len(X_val))

    print("MAE:",mt.MAE(y_val,y_hat))
    print("MSE:",mt.MSE(y_val,y_hat))
    print("RMSE:",mt.RMSE(y_val,y_hat))


