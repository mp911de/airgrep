"""dmgbuild settings for the macOS airgrep Utility disk image."""

defines = globals()["defines"]

format = "ULFO"
files = [defines["app"]]
symlinks = {"Applications": "/Applications"}

background = defines["background"]
icon = defines["icon"]

width, height, left_x, right_x, icon_y, icon_size = (int(number) for number in defines["geometry"].split(";"))

# The title bar adds 28 pt to the window.
window_rect = ((200, 120), (width, height + 28))
default_view = "icon-view"
text_size = 13
icon_locations = {
    "airgrep Utility.app": (left_x, icon_y),
    "Applications": (right_x, icon_y),
}

show_status_bar = False
show_tab_view = False
show_toolbar = False
show_pathbar = False
show_sidebar = False
