# ModelProfileSpec.smali — ADD AI model fields to the data class
#
# CURRENT constructor (line ~30):
# .method public constructor <init>(Ljava/lang/String;ZI)V
#     # roles: String, endToEnd: boolean, inputSize: int
#
# NEW constructor with AI fields:
# .method public constructor <init>(Ljava/lang/String;ZILjava/lang/String;Ljava/lang/String;IFFF)V
#     .parameter "roles"
#     .parameter "endToEnd"
#     .parameter "inputSize"
#     .parameter "aiModelPath"        # Path to .mnn / .tflite model
#     .parameter "aiParamPath"        # Path to param / metadata file (optional)
#     .parameter "aiInputSize"        # AI model input resolution (e.g., 320, 640)
#     .parameter "confidenceThreshold" # Default 0.5
#     .parameter "nmsThreshold"       # Default 0.45
#     .parameter "maxDetections"      # Default 100
#
# ADD these instance fields:
.field private aiModelPath:Ljava/lang/String;
.field private aiParamPath:Ljava/lang/String;
.field private aiInputSize:I
.field private confidenceThreshold:F
.field private nmsThreshold:F
.field private maxDetections:I

# ADD getter methods:
.method public final getAiModelPath()Ljava/lang/String;
    .locals 1
    iget-object p0, p0, Lcom/aimbuddy/ModelProfileSpec;->aiModelPath:Ljava/lang/String;
    return-object p0
.end method

.method public final getAiParamPath()Ljava/lang/String;
    .locals 1
    iget-object p0, p0, Lcom/aimbuddy/ModelProfileSpec;->aiParamPath:Ljava/lang/String;
    return-object p0
.end method

.method public final getAiInputSize()I
    .locals 1
    iget p0, p0, Lcom/aimbuddy/ModelProfileSpec;->aiInputSize:I
    return p0
.end method

.method public final getConfidenceThreshold()F
    .locals 1
    iget p0, p0, Lcom/aimbuddy/ModelProfileSpec;->confidenceThreshold:F
    return p0
.end method

.method public final getNMSThreshold()F
    .locals 1
    iget p0, p0, Lcom/aimbuddy/ModelProfileSpec;->nmsThreshold:F
    return p0
.end method

.method public final getMaxDetections()I
    .locals 1
    iget p0, p0, Lcom/aimbuddy/ModelProfileSpec;->maxDetections:I
    return p0
.end method

# UPDATE copy() method to include new fields:
# .method public final copy(Ljava/lang/String;ZILjava/lang/String;Ljava/lang/String;IFFF)Lcom/aimbuddy/ModelProfileSpec;
#     new-instance p0, Lcom/aimbuddy/ModelProfileSpec;
#     invoke-direct {p0, p1, p2, p3, p4, p5, p6, p7, p8, p9}, Lcom/aimbuddy/ModelProfileSpec;-><init>(Ljava/lang/String;ZILjava/lang/String;Ljava/lang/String;IFFF)V
#     return-object p0
# .end method

# UPDATE componentN() methods for destructuring (add component4-component9)

# UPDATE equals()/hashCode()/toString() to include new fields
