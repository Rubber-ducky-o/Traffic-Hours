import pandas as pd
from pathlib import Path

class DataError(Exception):

    def __init__(self,message,invalid_rows=None,invalid_cols = None):
        super().__init__(message)
        self.invalid_rows = invalid_rows
        self.invalid_cols = invalid_cols


def find_traffic_files(directory: str | Path) -> list[Path]:

    lst_of_paths = []

    current_file = Path(directory).resolve()

    main_path = current_file

    if not main_path.exists():
        raise FileNotFoundError(f"Directory not found: {main_path}")


    if not main_path.is_dir():
        raise NotADirectoryError

    lst_of_files = sorted(list(main_path.rglob("d07_text_station_5min*.txt")))


    for files in lst_of_files:

        if not files.is_file():
            continue

        lst_of_paths.append(files)


    if len(lst_of_paths) == 0:
        raise FileNotFoundError(f"No relative paths were found")


    return lst_of_paths


def load_traffic(file_name: str | Path) -> pd.DataFrame:

    titles = ["timestamp","station_id","district","Freeway","Direction","Lane Type","Station Length","Samples","Percent Observed","Total Flow","Avg Occupancy","Avg Speed",]

    dataFrame = pd.read_csv(file_name,sep = ",",header =None, names =titles,usecols = range(0,12))

    return dataFrame


def analyze_station_coverage(traffic: pd.DataFrame) -> pd.DataFrame:

    if not isinstance(traffic,pd.DataFrame):
        raise DataError("DataFrame passed is not a DataFrame")

    if traffic.empty:
        raise DataError("DataFrame has no data to analyze")

    group = traffic.groupby("station_id")

    Frame = pd.DataFrame({
        "total_observations": group["Avg Speed"].size(),
        "valid_speeds": group["Avg Speed"].count(),
        "coverage": (group["Avg Speed"].count() / group["Avg Speed"].size()) * 100
    })

    return Frame.reset_index()


def summarize_coverage(coverage : pd.DataFrame) -> dict:
    keys = ["no_coverage","poor_coverage","moderate_coverage","high_coverage","complete_coverage"]
    coverage_total = dict.fromkeys(keys,None)

    col = coverage["coverage"]

    coverage_total["no_coverage"] = (col == 0).sum()
    coverage_total["poor_coverage"] = ((col> 0) & (col < 50)).sum()
    coverage_total["moderate_coverage"] = ((col >= 50) & (col < 90)).sum()
    coverage_total["high_coverage"] = ((col >= 90) & (col < 100)).sum()
    coverage_total["complete_coverage"] = (col == 100).sum()

    return coverage_total


def analyze_station_types(traffic: pd.DataFrame) -> pd.DataFrame:

    group = traffic.groupby("Lane Type")

    Frame = pd.DataFrame({
        "Unique Stations": group["station_id"].nunique(),
        "Total observations": group["Avg Speed"].size(),
        "Valid Speeds": group["Avg Speed"].count(),
        "Coverage":(group["Avg Speed"].count() / group["Avg Speed"].size()) * 100,
    })

    return Frame.reset_index()



if __name__ == "__main__":
    data = find_traffic_files("data")
    traffic = load_traffic(data[0])
    print("-" * 30)

    print(traffic.head())
    print(traffic.shape)
    print(traffic.dtypes)
    print(traffic.isna().sum())

    print("-" * 30)

    coverage = analyze_station_coverage(traffic)


    print(coverage.head())
    print(coverage.shape)
    print(coverage["coverage"].describe())

    print("-" * 30)

    summary = summarize_coverage(coverage)

    print(summary)
    print("Total Stations: ", sum(summary.values()))

    print("-" * 30)

    station_types = analyze_station_types(traffic)
    print(station_types.to_string(index=False))

    print("-" * 30)

