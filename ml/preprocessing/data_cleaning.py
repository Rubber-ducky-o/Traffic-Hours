import pandas as pd
from . import data_loader as dl


def filter_lane_types(traffic : pd.DataFrame,lane_types: list[str]) -> pd.DataFrame:

    if len(lane_types) == 0:
        raise dl.DataError("No Lanes provided for filtering")


    mask = traffic["Lane Type"].isin(lane_types)

    cpy_traffic = traffic[mask].copy()

    return cpy_traffic

def convert_timestamps(traffic: pd.DataFrame) -> pd.DataFrame:

    cpy_traffic = traffic.copy()

    cpy_traffic["timestamp"] =  pd.to_datetime(cpy_traffic["timestamp"],errors="coerce",format="%m/%d/%Y %H:%M:%S")

    if cpy_traffic["timestamp"].isna().any():
        raise dl.DataError("Frame Contains missing timestamps")

    return cpy_traffic

def analyze_observation_quality(traffic: pd.DataFrame) -> dict:
    keys = ["no_observed","partially_observed","fully_observed","zero_samples"]

    Observations = dict.fromkeys(keys,None)

    samples = traffic["Samples"]
    observe = traffic["Percent Observed"]

    Observations["no_observed"] = (observe == 0).sum()
    Observations["partially_observed"] = ((observe > 0) & (observe < 100)).sum()
    Observations["fully_observed"] = ((observe == 100)).sum()
    Observations["zero_samples"] = (samples == 0).sum()

    return Observations

def analyze_invalid_values(traffic: pd.DataFrame) ->dict:
    keys = ["invalid_speed","invalid_flow","invalid_occupancy","invalid_length","invalid_samples","invalid_percent_observed"]

    impossible = dict.fromkeys(keys,None)

    impossible["invalid_speed"] = (traffic["Avg Speed"] < 0).sum()
    impossible["invalid_flow"] = (traffic["Total Flow"] < 0).sum()
    impossible["invalid_occupancy"] = ((traffic["Avg Occupancy"] < 0) | (traffic["Avg Occupancy"] > 1)).sum()
    impossible["invalid_length"] = (traffic["Station Length"] <= 0).sum()
    impossible["invalid_samples"] = (traffic["Samples"] < 0).sum()
    impossible["invalid_percent_observed"] = ((traffic["Percent Observed"] < 0) | (traffic["Percent Observed"] > 100)).sum()

    return impossible

def count_dup(traffic : pd.DataFrame) -> int:
    return int(traffic.duplicated(subset=["station_id","timestamp"]).sum())


def sort_traffic(traffic : pd.DataFrame) -> pd.DataFrame:
    traffic_sorted = traffic.sort_values(by=["station_id","timestamp"],ascending=True)
    return traffic_sorted.reset_index(drop=True)


if __name__ == "__main__":
    data = dl.find_traffic_files("data")
    traffic = dl.load_traffic(data[0])

    filtered = filter_lane_types(traffic,["ML"])
    print(filtered["station_id"].nunique())
    print(filtered["Avg Speed"].isna().sum())
    print(filtered["Lane Type"].unique())

    columns = [
        "Avg Speed",
        "Total Flow",
        "Station Length",
        "Samples",
        "Percent Observed"
    ]

    print(filtered[columns].describe().to_string())

    filtered = convert_timestamps(filtered)
    print(filtered["timestamp"].dtype)

    quality = analyze_observation_quality(filtered)
    print(quality)

    total = (quality["no_observed"] + quality["partially_observed"] + quality["fully_observed"])

    print(" Total classified observations: ",total)
    print("Total dataset observations: ",len(filtered))

    print(analyze_invalid_values(filtered))
    print(filtered.isna().sum())

    print("Duplicate observations:",count_dup(filtered))

    sorted_traffic = sort_traffic(filtered)

    print(sorted_traffic[["station_id","timestamp","Avg Speed"]].head(10))
    print(sorted_traffic.shape)
    print("Duplicates: ",count_dup(sorted_traffic))