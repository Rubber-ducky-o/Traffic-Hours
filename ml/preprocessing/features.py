import pandas as pd
import numpy as np
from . import data_loader as dl
from . import data_cleaning as dc

def add_time_features(traffic : pd.DataFrame) -> pd.DataFrame:

    new_traffic = traffic.assign(
        hour= traffic["timestamp"].dt.hour,
        minute= traffic["timestamp"].dt.minute,
        dayofweek= traffic["timestamp"].dt.day_of_week,
        is_weekend= (traffic["timestamp"].dt.day_of_week >= 5).astype(int),
        time_bucket= traffic["timestamp"].dt.hour * 12 + (traffic["timestamp"].dt.minute // 5)
    )

    return new_traffic

def add_cyclicial_features(traffic : pd.DataFrame) -> pd.DataFrame:
    new_traffic = traffic.assign(
        time_sin = np.sin(2 * np.pi * traffic["time_bucket"] / 288),
        time_cos= np.cos(2 * np.pi * traffic["time_bucket"]  / 288),
        day_sin= np.sin(2 * np.pi * traffic["dayofweek"] / 7),
        day_cos= np.cos(2 * np.pi * traffic["dayofweek"]  / 7)
    )
    return new_traffic

def add_speed_lag(traffic: pd.DataFrame,lags: list[int]) ->pd.DataFrame:
    copy_traffic = traffic.copy()
    group = traffic.groupby("station_id")
    for lag in lags:
        previous_speed = group["Avg Speed"].shift(lag)
        previous_timestamp = group["timestamp"].shift(lag)
        elapsed_time = traffic["timestamp"] - previous_timestamp
        expected_time = pd.Timedelta(minutes=5 * lag)
        copy_traffic[f"speed_lag_{lag}"] = previous_speed.where(elapsed_time == expected_time)

    return copy_traffic

def rolling_features(traffic: pd.DataFrame, windows: list[int]) -> pd.DataFrame:
    copy = traffic.copy()
    group = traffic.groupby("station_id")
    for window in windows:

        previous_timestamp = group["timestamp"].shift(window - 1)

        elapsed_time = traffic["timestamp"] - previous_timestamp
        expected_time = pd.Timedelta(minutes=5 * (window - 1))
        valid_window = elapsed_time == expected_time

        rolling_mean  = group["Avg Speed"].transform(lambda x: x.rolling(window=window).mean())
        copy[f"speed_rolling_mean_{window}"] = rolling_mean.where(valid_window)

        rolling_std = group["Avg Speed"].transform(lambda x: x.rolling(window=window).std())
        copy[f"speed_rolling_std_{window}"] = rolling_std.where(valid_window)

        rolling_min = group["Avg Speed"].transform(lambda x: x.rolling(window=window).min())
        copy[f"speed_rolling_min_{window}"] = rolling_min.where(valid_window)

        rolling_max = group["Avg Speed"].transform(lambda x: x.rolling(window=window).max())
        copy[f"speed_rolling_max_{window}"] = rolling_max.where(valid_window)

    return copy

def add_speed_targets(traffic: pd.DataFrame, horizons: list[int]) -> pd.DataFrame:
    copy = traffic.copy()
    group = traffic.groupby("station_id")

    for horizon in horizons:
        future_speed = group["Avg Speed"].shift(-horizon)
        future_timestamp = group["timestamp"].shift(-horizon)

        elapsed_time = future_timestamp - traffic["timestamp"]

        expected_time = pd.Timedelta(minutes= 5 * horizon)
        copy[f"target_speed_{horizon * 5}min"] = future_speed.where(elapsed_time == expected_time)

    return copy

def extract_features_target(traffic: pd.DataFrame,feature_columns: list[str],target: str) ->tuple[np.ndarray,np.ndarray]:
    if target not in traffic.columns:
        raise dl.DataError(f"Error: {target} column does not exist in DataFrame")

    traffic_cols = set(traffic.columns)
    feature_set = set(feature_columns)
    missing = feature_set.difference(traffic_cols)

    if missing:
        raise dl.DataError(f"Missing feature columns: {missing}")

    for column in feature_columns:
        if column.startswith("target_speed_") or column == target:
            raise dl.DataError("Target cannot be an input feature")

    X = traffic[feature_columns].to_numpy(dtype=np.float64)
    y = traffic[target].to_numpy(dtype=np.float64)

    return X,y



if __name__=="__main__":
    data = dl.find_traffic_files("data")
    traffic = dl.load_traffic(data[0])

    filtered = dc.filter_lane_types(traffic,["ML"])
    filtered = dc.convert_timestamps(filtered)

    sorted_traffic = dc.sort_traffic(filtered)
    featured = add_time_features(sorted_traffic)
    print(featured[["timestamp","hour","minute","dayofweek","is_weekend","time_bucket"]].head(10))

    print(featured.shape)

    featured = add_cyclicial_features(featured)
    print(featured[["time_bucket","time_sin","time_cos","dayofweek","day_sin","day_cos"]].head())

    print(featured.shape)

    featured = add_speed_lag(featured,[1,2,3,6,12])

    print(featured[["station_id","timestamp","Avg Speed","speed_lag_1","speed_lag_2","speed_lag_6","speed_lag_12"]].head(15))
    print(featured.shape)

    print(featured[["speed_lag_1","speed_lag_2","speed_lag_3","speed_lag_6","speed_lag_12"]].isna().sum())

    featured = rolling_features(featured,[3,6,12])
    columns = [
        "station_id",
        "timestamp",
        "Avg Speed",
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

    print(featured[columns].head(15))
    print(featured.shape)
    print(featured[columns].isna().sum())
