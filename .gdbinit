# gdb's settings for nanoMMO. gdb reads this file when it starts in this
# folder, once it's been told the folder is safe, as the debug image's own
# gdbinit tells it for /src. On your own machine, add this line to
# ~/.config/gdb/gdbinit, with the folder you cloned to:
#   add-auto-load-safe-path ~/nanoMMO/.gdbinit

# A struct's fields a line each, not all on one.
set print pretty on
# protobuf's classes are full of static members, the same in every message.
set print static-members off
# Asio and civetweb start and end threads as they go, a line each.
set print thread-events off
# The commands from one session are there in the next, with the up arrow.
set history save on

# step goes into our functions, and over the standard library's and those of
# the libraries FetchContent fetched, such as std::min's.
skip -gfi /usr/include/c++/*
skip -gfi */_deps/*

# Printers for our own types, pb, and $monster and $player.
source scripts/gdb/nanommo.py
