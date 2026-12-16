#!/usr/bin/env python3
__doc__="""A wrapper script around clang-format, suitable for linting multiple files
and to use for continuous integration.

This is an alternative API for the clang-format command line.
It runs over multiple files and directories in parallel.
A diff output is produced and a sensible exit code is returned.

"""

import argparse
import difflib
import fnmatch
import multiprocessing
import os
import signal
import subprocess
import sys
import traceback

from functools import partial

if sys.version_info < (3, 6):
    print('Need Python 3.6 or Better.')


DEFAULT_EXTENSIONS = 'c,h,C,H,cpp,hpp,cc,hh,c++,h++,cxx,hxx'


class ExitStatus:
    SUCCESS = 0
    DIFF = 1
    TROUBLE = 2


def list_files(files, recursive=False, extensions=None, exclude=None):
    if extensions is None:
        extensions = []
    if exclude is None:
        exclude = []

    out = []
    for file in files:
        if recursive and os.path.isdir(file):
            for dirpath, dnames, fnames in os.walk(file):
                fpaths = [os.path.join(dirpath, fname) for fname in fnames]
                for pattern in exclude:
                    # os.walk() supports trimming down the dnames list
                    # by modifying it in-place,
                    # to avoid unnecessary directory listings.
                    dnames[:] = [
                        x for x in dnames
                        if
                        not fnmatch.fnmatch(os.path.join(dirpath, x), pattern)
                    ]
                    fpaths = [
                        x for x in fpaths if not fnmatch.fnmatch(x, pattern)
                    ]
                for f in fpaths:
                    ext = os.path.splitext(f)[1][1:]
                    if ext in extensions:
                        out.append(f)
        else:
            out.append(file)
    return out


class DiffError(Exception):
    def __init__(self, message, errs=None):
        super(DiffError, self).__init__(message)
        self.errs = errs or []


class UnexpectedError(Exception):
    def __init__(self, message, exc=None):
        super(UnexpectedError, self).__init__(message)
        self.formatted_traceback = traceback.format_exc()
        self.exc = exc


def run_clang_format_diff_wrapper(args, file):
    try:
        return run_clang_format_diff(args, file)
    except DiffError as d:
        raise DiffError(*d.args)  # unpack all its arguments
    except Exception as e:
        raise UnexpectedError(f'{file}: {e.__class__.__name__}: {e}', e)


def run_clang_format_diff(args, file):
    try:
        with open(file, 'r', encoding='utf-8') as f:
            original = f.readlines()
    except IOError as exc:
        raise DiffError(*exc.args)  # get all IOError argument to DiffError
    invocation = [args.clang_format_executable, file]

    # Use of utf-8 to decode the process output.
    #
    # Hopefully, this is the correct thing to do.
    #
    # It's done due to the following assumptions (which may be incorrect):
    # - clang-format will returns the bytes read from the files as-is,
    #   without conversion, and it is already assumed that the files use utf-8.
    # - if the diagnostics were internationalized, they would use utf-8:
    #   > Adding Translations to Clang
    #   >
    #   > Not possible yet!
    #   > Diagnostic strings should be written in UTF-8,
    #   > the client can translate to the relevant code page if needed.
    #   > Each translation completely replaces the format string
    #   > for the diagnostic.
    #   > -- http://clang.llvm.org/docs/InternalsManual.html#internals-diag-translation
    #
    # It's not pretty, due to Python 2 & 3 compatibility.

    try:
        proc = subprocess.Popen(invocation,
                                stdout=subprocess.PIPE,
                                stderr=subprocess.PIPE, universal_newlines=True,
                                encoding='utf-8')
    except OSError as exc:
        raise DiffError(*exc.args)  # get all OSError argument to DiffError
    # hopefully the stderr pipe won't get full and block the process
    proc_stdout = proc.stdout
    proc_stderr = proc.stderr
    # just in case Return None
    outs = proc_stdout.readlines() if proc_stdout else []
    errs = proc_stderr.readlines() if proc_stderr else []
    proc.wait()
    if proc.returncode:
        message = f"clang-format exited with status {proc.returncode}: '{file}'"
        raise DiffError(message, errs)
    # already in difflib.unified_diff. ``n`` is default to 3
    return list(difflib.unified_diff(
        original, outs, fromfile=f'{file}\t(original)',
        tofile=f'{file}\t(reformatted)')), errs


def colorize(diff_lines):
    bold = lambda s: f'\x1b[1m{s}\x1b[0m'
    cyan = lambda s: f'\x1b[36m{s}\x1b[0m'
    green = lambda s: f'\x1b[32m{s}\x1b[0m'
    red = lambda s: f'\x1b[31m{s}\x1b[0m'

    for line in diff_lines:
        if line[:4] in ['--- ', '+++ ']:
            yield bold(line)
        elif line.startswith('@@ '):
            yield cyan(line)
        elif line.startswith('+'):
            yield green(line)
        elif line.startswith('-'):
            yield red(line)
        else:
            yield line


def print_trouble(prog, message, use_colors):
    error_text = 'error:'
    if use_colors:
        error_text = f'\x1b[1m\x1b[31m{error_text}\x1b[0m'  # Bold Red
    print("{}: {} {}".format(prog, error_text, message), file=sys.stderr)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    ## Format executable
    parser.add_argument('--clang-format-executable',
                        metavar='EXECUTABLE', default='clang-format',
                        help='path to the clang-format executable')
    ## File Extensions
    parser.add_argument('--extensions', default=DEFAULT_EXTENSIONS,
                        help=f'comma separated list of file extensions'
                             f' (default: {DEFAULT_EXTENSIONS})')
    ## Recision
    parser.add_argument('-r', '--recursive',
                        action='store_true',
                        help='run recursively over directories')
    ## Files
    parser.add_argument('files', metavar='file', nargs='+')
    ## Quiet
    parser.add_argument('-q', '--quiet',action='store_true')
    ## Number Jobs (or workers :])
    parser.add_argument('-j',
                        metavar='N', type=int, default=0,
                        help='run N clang-format jobs in parallel'
                             ' (default number of cpus)')
    ## Color Choice
    parser.add_argument('--color',
                        default='auto', choices=['auto', 'always', 'never'],
                        help='show colored diff (default: auto)')
    ## Exclude Pattern
    parser.add_argument('-e', '--exclude',
                        metavar='PATTERN', action='append', default=[],
                        help='exclude paths matching the given glob-like'
                             ' pattern(s) from recursive search')

    args = parser.parse_args()

    # use default signal handling, like diff return SIGINT value on ^C
    # https://bugs.python.org/issue14229#msg156446
    signal.signal(signal.SIGINT, signal.SIG_DFL)
    if hasattr(signal, "SIGPIPE"):
        # compatibility, SIGPIPE does not exist on Windows
        signal.signal(signal.SIGPIPE, signal.SIG_DFL)

    if args.color == 'auto':  # Default
        is_output_colored = sys.stderr.isatty()
    elif args.color == 'always':
        is_output_colored = True
    else:  #  args.color == 'never':
        is_output_colored = False

    return_code = ExitStatus.SUCCESS
    files = list_files(args.files,
                       recursive=args.recursive, exclude=args.exclude,
                       extensions=args.extensions.split(','))

    if not files:
        return None

    # make sure minimal is 1 and maximal is same number of logic CPU
    num_jobs = max(1, min(args.j, multiprocessing.cpu_count()))

    if num_jobs == 1:
        # execute directly instead of in a pool,
        # less overhead, simpler stacktraces
        it = (run_clang_format_diff_wrapper(args, file) for file in files)
        pool = None
    else:
        pool = multiprocessing.Pool(num_jobs)
        it = pool.imap_unordered(partial(run_clang_format_diff_wrapper, args),
                                 files)
    while True:
        try:
            outs, errs = next(it)
        except StopIteration:
            break
        except DiffError as e:
            print_trouble(parser.prog, str(e), use_colors=is_output_colored)
            return_code = ExitStatus.TROUBLE
            # unpack and make sure newline between errors
            print(*e.errs, sep="\n", file=sys.stderr)
        except UnexpectedError as e:
            print_trouble(parser.prog, str(e), use_colors=is_output_colored)
            print(e.formatted_traceback, file=sys.stderr)
            return_code = ExitStatus.TROUBLE
            # stop at the first unexpected error,
            # something could be very wrong,
            # don't process all files unnecessarily
            if pool:
                pool.terminate()
            break
        else:
            # unpack and make sure newline between errors
            print(*errs, sep="\n", file=sys.stderr)
            if not outs:  # empty list is Falsy value :]
                continue
            if not args.quiet:
                diff_lines = colorize(outs) if is_output_colored else outs
                print(*diff_lines, sep="")  # unpack all lines of diff
            if return_code == ExitStatus.SUCCESS:
                return_code = ExitStatus.DIFF
    return return_code


if __name__ == '__main__':
    error_code = main()
    if error_code:  # show error code Only if it fails
        exit(error_code)