# env:xdm1241-ui is built -Os; the code run for every band of every frame
# is built -O2 (platformio.ini): these two files, with the same flags
# otherwise, and app_render (APP_HOT in lib/app/app.c, on for this image
# only: the other images stay -Os throughout).
Import("env")

env.Append(CPPDEFINES=["APP_HOT_O2"])

HOT = ("lib/ui/ui.c", "lib/display/lcd.c")


def o2(env, node):
    if not node.srcnode().get_abspath().replace("\\", "/").endswith(HOT):
        return node
    return env.Object(node, CCFLAGS=[f for f in env["CCFLAGS"] if f != "-Os"] + ["-O2"])


env.AddBuildMiddleware(o2)
