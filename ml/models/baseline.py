from ml.preprocessing import data_loader as dl
from ml.preprocessing import data_cleaning as dc
from ml.preprocessing import features as ft
from ml.preprocessing import dataset as ds
from ml.preprocessing import pipeline as p
from ml.models.base_model import Model
from ml.eval import metrics as mt
from ml.eval import reports as r
from ml import config as c
import numpy as np

class Persistence(Model):

    def __init__(self,model_name: str = "Persistence"):
        super().__init__(model_name)
        self.speed_index = c.FEATURE_COLUMNS.index("Avg Speed")

    def fit(self, X: np.ndarray, y: np.ndarray) -> None:
        pass

    def predict(self, X: np.ndarray) -> np.ndarray:

        return X[:, self.speed_index]



if __name__ == "__main__":
    files = dl.find_traffic_files("data")
    traffic = dl.load_traffic(files[0])

    pipeline = p.Pipeline()

    data = pipeline.preprocess_data(traffic,c.TARGET_COLUMN)

    train, val, test = ds.splitting_by_order(data)

    X_train, y_train = ft.extract_features_target(train,c.FEATURE_COLUMNS,c.TARGET_COLUMN)
    X_val, y_val = ft.extract_features_target(val,c.FEATURE_COLUMNS,c.TARGET_COLUMN)

    model = Persistence()
    model.fit(X_train,y_train)

    y_train_pred = model.predict(X_train)
    y_val_pred = model.predict(X_val)

    training_results = mt.evalute_reg(y_train,y_train_pred)
    valid_results = mt.evalute_reg(y_val,y_val_pred)


    report = r.Report("PERSISTANCE")
    report.print_results(training_results,valid_results)