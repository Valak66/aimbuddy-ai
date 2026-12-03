# NativeBridge.smali — ADD these new native method declarations after line 229 (after usesColourDetection)
# Insert before the "# virtual methods" section (line 232)

.method public static final native loadAIModel(Ljava/lang/String;Ljava/lang/String;I)Z
.end method

.method public static final native aiDetect(Landroid/hardware/HardwareBuffer;J)[F
.end method

.method public static final native aiGetInputSize()I
.end method

.method public static final native aiGetNumClasses()I
.end method

.method public static final native aiSetConfidenceThreshold(F)V
.end method

.method public static final native aiSetNMSThreshold(F)V
.end method

.method public static final native aiShutdown()V
.end method

# Also add this helper method for getting detection results as float array:
# [x1, y1, x2, y2, confidence, class_id, ...] for each detection
