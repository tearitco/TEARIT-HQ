Lessons from the Boss. Follow them.
- Plain C, gnu11, one file, no warnings with -Wall -Wextra. Include every header you use.
- Check every fopen. A missing file is a normal case, not a crash.
- Text rows are split on '|'. The last field may itself contain '|'. Ignore lines that are not the row kind you want.
- Print exactly what the task says, nothing else.
- A program that changes folder must turn relative paths into full paths first.
