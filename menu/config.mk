# The name shown in the game and on the About page.
MENU_NAME := OpenLeonida

# Names the payload (build/<id>.elf) and the folder on the console for settings and logs
# (/data/<id>). Lowercase letters, digits, - and _ only.
MENU_ID := openleonida

# The folder in menu/themes/ whose look the menu has at first. The other themes have what they leave out from it.
DEFAULT_THEME := Dusk Compact

# A file on the web with only the newest version in it, which the menu asks for each time it is loaded, unless the player
# switched that off. Ours has the version of the latest release. In a fork, make it a file of your own, or remove the
# line: then it never asks.
UPDATE_URL := https://raw.githubusercontent.com/jamesst20/OpenLeonidaMenu/payloads/VERSION
