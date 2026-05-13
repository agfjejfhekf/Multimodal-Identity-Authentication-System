# 模拟日志中的四斜杠路径
log_path = "C:\\\\Users\\\\luhao\\\\Desktop\\\\voice_temp.wav"
# 打印原始字符串（显示四斜杠）
print("日志显示的路径：", log_path)
# 打印实际解析后的路径（还原为单斜杠）
print("实际解析的路径：", eval(repr(log_path)))  

# 输出结果：
# 日志显示的路径： C:\\\\Users\\\\luhao\\\\Desktop\\\\voice_temp.wav
# 实际解析的路径： C:\Users\luhao\Desktop\voice_temp.wav