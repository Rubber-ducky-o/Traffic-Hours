from ml.preprocessing import data_loader as dl
from ml.preprocessing import data_cleaning as dc
from ml.preprocessing import features as ft
from ml.preprocessing import dataset as ds
from ml.eval import metrics as mt
from . import error as err
import numpy as np
import pandas as pd


def predict_persistence(traffic : pd.DataFrame) -> np.ndarray:
    if "Avg Speed" not in traffic:
        raise err.ModelError("Baseline","Missing Data")

    arr_speed = traffic["Avg Speed"].to_numpy()

    return arr_speed



if __name__ == "__main__":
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

    train, val, test = ds.splitting_by_order(prepared)
    y_true = val["target_speed_15min"].to_numpy()
    y_hat = predict_persistence(val)

    print("y_true shape",y_true.shape)
    print("y_hat shape",y_hat.shape)
    print("y_true dimensions",y_true.ndim)
    print("y_hat dimensions",y_hat.ndim)



    print("Baseline - 15-minute forecast")
    print("Validation observations: ",len(val))
    print("MAE:", mt.MAE(y_true,y_hat))
    print("MSE:",mt.MSE(y_true,y_hat))
    print("RMSE:",mt.RMSE(y_true,y_hat))
