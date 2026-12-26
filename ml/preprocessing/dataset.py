from . import data_cleaning as dc
from . import features as ft
from . import data_loader as dl
import numpy as np
import pandas as pd

def prepare_dataset(traffic: pd.DataFrame, target: str) -> pd.DataFrame:

    if target not in traffic.columns:
        raise dl.DataError(f"column {target} does not exist within traffic DataFrame")

    required_columns = traffic.columns[traffic.columns.str.startswith(("speed_lag_","speed_rolling_"))].tolist()
    required_columns.append(target)


    filtered_traffic = traffic.dropna(subset=required_columns)

    return filtered_traffic.reset_index(drop=True)

def splitting_by_order(traffic: pd.DataFrame,train_ratio: float = 0.5,val_ratio: float = 0.25,minute: int = 15) -> tuple[pd.DataFrame,pd.DataFrame,pd.DataFrame]:

    timestamps = traffic["timestamp"].drop_duplicates().sort_values().reset_index(drop=True)

    tbi = int(len(timestamps) * train_ratio)
    vbi = int(len(timestamps) * (val_ratio + train_ratio))

    tr_end = timestamps.iloc[tbi]
    val_end = timestamps.iloc[vbi]

    target_time = traffic["timestamp"] + pd.Timedelta(minutes=minute)

    tr = traffic[(traffic["timestamp"] < tr_end) & (target_time < tr_end)]
    val = traffic[(traffic["timestamp"] >= tr_end) & (target_time < val_end)]
    test = traffic[(traffic["timestamp"] >= val_end)]

    return tr, val, test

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
    prepared = prepare_dataset(featured,"target_speed_15min")

    train, val, test = splitting_by_order(prepared)

    for name, dataset in [("Training",train),("Validation",val),("Testing",test)]:
        print(name)
        print("Shape:",dataset.shape)
        print("Start:",dataset["timestamp"].min())
        print("End:", dataset["timestamp"].max())
        print("-" *30)