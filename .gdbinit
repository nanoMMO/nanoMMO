# gdb loads this once ~/.config/gdb/gdbinit has this line, with the path of the clone.
# add-auto-load-safe-path ~/nanoMMO/.gdbinit

set print pretty on
# protobuf's classes have many static members.
set print static-members off
# Asio and civetweb start and stop threads often, one line each.
set print thread-events off
set history save on

# step skips library functions such as std::min.
skip -gfi /usr/include/c++/*
skip -gfi */_deps/*

source scripts/gdb/nanommo.py
