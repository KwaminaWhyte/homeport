"""Where the converter gives up: bytes that are no code can be read as code without end, and a program can be too large for the Mac."""
import os, resource, sys

OFTEN = 1 << 16                 # instructions from one look at the memory to the next
PART = .75                      # of the Mac's memory
NOT_CODE = 'what it holds is not code that the converter can read ahead of time. It may be packed or encrypted'


def memory():
    """The most that this process has had, in bytes."""
    most = resource.getrusage(resource.RUSAGE_SELF).ru_maxrss
    return most if sys.platform == 'darwin' else most * 1024


def look(path, count, most, used=memory, have=None):
    """Called now and then with the instructions read so far. The converter reads each address once, and no instruction is shorter than
    a byte: so a program cannot have more of them than its file has bytes in all its parts."""
    if count > most:
        sys.exit(f'{path}: {NOT_CODE}')
    if used() > PART * (have or os.sysconf('SC_PAGE_SIZE') * os.sysconf('SC_PHYS_PAGES')):
        sys.exit(f'{path}: it is too large to be converted on a Mac with this much memory')

# Windows' calls after which a program has more than one thread: its loops then give the others their turn.
THREADS = {'CreateThread', '_beginthread', '_beginthreadex', 'timeSetEvent', 'WSARecv', 'WSARecvFrom', 'QueueUserWorkItem', 'TrySubmitThreadpoolCallback',
           'CreateThreadpoolWork', 'CreateThreadpoolTimer', 'CreateThreadpoolWait', 'CreateThreadpoolIo', 'CreateTimerQueueTimer', 'RegisterWaitForSingleObject',
           'BindIoCompletionCallback'}
