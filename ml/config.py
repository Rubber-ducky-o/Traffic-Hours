
LANE_TYPES = ["ML"]

HORIZON_MINUTES = 15
TRAIN_RATIO = 0.5
VAL_RATIO = 0.25


FEATURE_COLUMNS = ["Avg Speed",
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

TARGET_COLUMN = "target_speed_15min"

SPEED_LAGS = [1,2,3,6,12]

ROLLING_WINDOWS = [3,6,12]

PREDICTION_HORIZONS = [1,3,6,12]