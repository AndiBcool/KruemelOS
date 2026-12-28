# Vor dem Bauen: Der PlatformIO-Ordner (mit dem Benutzernamen des PCs) soll nicht in der Firmware stehen.
Import("env")
ordner = env.subst("$PROJECT_PACKAGES_DIR")
for p in {ordner, ordner.replace("\\", "/")}:
    env.Append(CCFLAGS=["-fmacro-prefix-map=%s=pakete" % p])
