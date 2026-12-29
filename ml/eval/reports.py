import matplotlib.pyplot as plt
import matplotlib.dates as mdates
from ml.eval import metrics as mt
import numpy as np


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

    def plot_train_vs_validation(self,train_res: dict[str,float], val_res: dict[str,float]):
        fig, ax = plt.subplots(1,3,figsize=(12,4))
        metrics = ["MAE","MSE","RMSE"]
        units = ["mph","mph²","mph"]

        for x in range(3):

            ax[x].bar(["Training","Validation"],[train_res[metrics[x]],val_res[metrics[x]]])
            ax[x].set_title(metrics[x])
            ax[x].set_ylabel(units[x])

        fig.suptitle(f"{self.model_name} - Training vs Validation")
        plt.tight_layout()
        plt.show()



    def plot_actual_vs_predicted(self,timestamp: np.ndarray,y_true: np.ndarray,y_pred: np.ndarray) -> None:
        fig, ax = plt.subplots(figsize=(12,5))

        ax.plot(timestamp,y_true,label="Actual Speed")
        ax.plot(timestamp,y_pred,label="Predicted Speed")

        ax.set_xlabel("Timestamp")
        ax.set_ylabel("mph")

        ax.legend()

        ax.set_title(f"{self.model_name} - Actual vs Predicted")
        ax.grid(True, alpha=0.3)
        ax.xaxis.set_major_formatter(mdates.DateFormatter("%H:%M"))

        fig.autofmt_xdate()
        plt.tight_layout()
        plt.show()



    def plot_residual_histogram(self,y_true: np.ndarray,y_pred: np.ndarray) -> None:

        mt.validate_inputs("Residual Histogram",y_true,y_pred)

        residuals = y_true - y_pred

        fig, ax = plt.subplots(figsize=(10,5))

        ax.hist(residuals,bins=50,color="steelblue",edgecolor="black",alpha=0.8)

        ax.axvline(x=0,color="red",linestyle="--",label="Zero Error")

        ax.set_title(f"{self.model_name} - Residual Distribution")
        ax.set_xlabel("Residual (mph)")
        ax.set_ylabel("Frequency")

        ax.legend()
        ax.grid(True,alpha=0.2)
        plt.tight_layout()
        plt.show()


    def plot_prediction_scatter(self,y_true: np.ndarray, y_pred: np.ndarray) -> None:

        mt.validate_inputs("Prediction Scatter", y_true,y_pred)

        fig, ax = plt.subplots(figsize=(7,7))

        ax.scatter(y_true,y_pred,alpha=0.1,s=5)

        lower = min(y_true.min(),y_pred.min())
        upper = max(y_true.max(),y_pred.max())


        ax.plot([lower,upper],[lower,upper],color="red",linestyle="--",label="Perfect Prediction")

        ax.set_xlim(lower,upper)
        ax.set_ylim(lower,upper)
        ax.set_aspect("equal")

        ax.set_title(f"{self.model_name} - Prediction Scatter")
        ax.set_xlabel("Actual Speed (mph)")
        ax.set_ylabel("Predicted Speed (mph")

        ax.legend()
        ax.grid(True,alpha=0.2)

        plt.tight_layout()
        plt.show()



    def plot_feature_importance(self,features_names: list[str],importance: np.ndarray) -> None:
        if len(features_names) != len(importance):
            raise ValueError("Features names and importance sizes must match")

        importance = np.abs(importance)
        indices = np.argsort(importance)

        sort_names = np.asarray(features_names)[indices]
        sort_import = importance[indices]

        fig, ax = plt.subplots(figsize=(10,9))

        ax.barh(sort_names,sort_import,color="steelblue",edgecolor="black",alpha=0.8)

        ax.set_title(f"{self.model_name} - Feature Importance")
        ax.set_xlabel("Importance Score")
        ax.set_ylabel("Features")

        ax.grid(True,axis="x",alpha=0.2)

        plt.tight_layout()
        plt.show()

    def plot_learning_curve(self,training_loss: np.ndarray,val_loss: np.ndarray,loss_name: str = "MSE") -> None:
        mt.validate_inputs("Learning Curve",training_loss,val_loss)

        epochs = np.arrange(1,len(training_loss) + 1)

        fig, ax = plt.subplots(figsize = (10,5))

        ax.plot(epochs,training_loss,color="steelblue",label="Training Loss",)

        ax.plot(epochs,val_loss,color="darkorange",label="Validation Loss")

        ax.set_title(f"{self.model_name} - Learning Curve")
        ax.set_xlabel("Epoch")
        ax.set_ylabel(loss_name)

        ax.legend()

        ax.grid(True,alpha=0.2)

        plt.tight_layout()
        plt.show()







