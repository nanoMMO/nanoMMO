# For gdb to read this, add the line to ~/.config/gdb/gdbinit with your folder.
# add-auto-load-safe-path ~/nanoMMO/.gdbinit

set print pretty on
# protobuf's classes are full of static members.
set print static-members off
# Asio and civetweb start and end threads as they go, a line each.
set print thread-events off
set history save on

# step goes over the libraries' functions, such as std::min.
skip -gfi /usr/include/c++/*
skip -gfi */_deps/*

source scripts/gdb/nanommo.py
