from ml.preprocessing import pipeline
import matplotlib.pyplot as plt


class Report:

    def __init__(self,model_name : str ="Baseline",):
        self.model_name = model_name

    def print_results(self,train_res: dict[str,float],val_res: dict[str,float]):


        print("=" * 65 )
        center = self.model_name.center(65)
        print(center)

        print("=" * 65)

        print("TRAINING")
        print("-" * 65)

        for metric, value in train_res.items():
            unit = "mph²" if metric == "MSE" else "mph"
            print(f"{metric:<5}: {value:.4f} {unit}")

        print("VALIDATION")
        print("-" * 65)
        for metric, value in val_res.items():
            unit = "mph²" if metric == "MSE" else "mph"
            print(f"{metric:<5}: {value:.4f} {unit}")

        print("=" * 65)



    def progress_bar():
        pass

    def feature_importance():
        pass

    def train_report():
        pass

    def predicted_report():
        pass

    def Train_v_Valid():
        pass

    def res_v_pred():
        pass








