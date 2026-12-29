from ml.preprocessing import data_loader as dl
from ml.preprocessing import data_cleaning as dc
from ml.preprocessing import features as ft
from ml.preprocessing import dataset as ds
from ml.eval import metrics as mt
from ml.models import error as err
from ml import config as c
import numpy as np
import pandas as pd


class Pipeline:

    def preprocess_data(self,traffic: pd.DataFrame, target: str) -> pd.DataFrame:
        filtered = dc.filter_lane_types(traffic,["ML"])
        filtered = dc.convert_timestamps(filtered)
        sorted_traffic = dc.sort_traffic(filtered)
        featured = ft.add_time_features(sorted_traffic)
        featured = ft.add_cyclicial_features(featured)
        featured = ft.add_speed_lag(featured,c.SPEED_LAGS)
        featured = ft.rolling_features(featured,c.ROLLING_WINDOWS)
        featured = ft.add_speed_targets(featured,c.PREDICTION_HORIZONS)


        return ds.prepare_dataset(featured,target)

if __name__ == "__main__":
    files = dl.find_traffic_files("data")
    traffic = dl.load_traffic(files[0])

    pipeline = Pipeline()
    prepared = pipeline.preprocess_data(traffic,c.TARGET_COLUMN)

    print("Original shape:", traffic.shape)
    print("Prepared shape:",prepared.shape)