
class ModelError(Exception):
    def __init__(self,TypeofModel: str =None,TypeofError: str = None):
        self.TypeofModel = TypeofModel
        self.TypeofError = TypeofError
        super().__init__(f"Model {TypeofModel} raised: {TypeofError}")
