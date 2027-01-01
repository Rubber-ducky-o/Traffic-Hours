from ml.models.base_model import Model
from ml.eval import metrics as mt
import numpy as np
from itertools import product
import time

class TuningError(Exception):
    def __init__(self,TuningError: str =None,TypeofError: str = None):
        self.TuningError = TuningError
        self.TypeofError = TypeofError
        super().__init__(f"Model {TuningError} raised: {TypeofError}")


def combinations(param_grid: dict) -> list[dict]:
    keys = param_grid.keys()
    values = list(param_grid.values())
    comb = list(product(*values))

    results = []

    for combo in comb:
        results.append(dict(zip(keys,combo)))

    return results


def grid_search(model_class, param_grid: dict, X_train: np.ndarray, y_train: np.ndarray,X_val: np.ndarray,y_val: np.ndarray) -> list[dict]:
    results = []
    configs = combinations(param_grid)

    for params in configs:

        model = model_class(**params)

        start = time.perf_counter()

        model.fit(X_train,y_train)

        training_time = time.perf_counter() - start

        y_train_pred = model.predict(X_train)
        start = time.perf_counter()

        y_val_pred = model.predict(X_val)

        inference_time = time.perf_counter() - start

        training_result = mt.evalute_reg(y_train,y_train_pred)
        validation_result = mt.evalute_reg(y_val,y_val_pred)


        results.append({
            "params":params,
            "training_metrics": training_result,
            "validation_metrics": validation_result,
            "training_time": training_time,
            "inference_time": inference_time
        })


    return results

def best_result(results: list[dict],metric: str ="MAE") -> dict:

    if not results:
        raise TuningError("Best Result","results is empty")

    if metric not in ["MAE","MSE","RMSE"]:
        raise TuningError("Metrics","Metric does not exist")


    best = min(results, key= lambda result: result["validation_metrics"][metric])

    return best