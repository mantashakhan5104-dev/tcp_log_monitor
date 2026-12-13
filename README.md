# tcp_log_monitor
 Built a multi-threaded C++ server on POSIX sockets, one thread per client • Added mutex-protected shared logging and per-request latency tracking • Wrote a Python log monitor that flags repeated errors and latency spikes • Validated end to end under concurrent load using real generated log data
