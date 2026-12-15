# `cbg/Time.cbg`

Import with `import "Time";`.

## Clock identifiers

Static constants: `CLOCK_REALTIME`, `CLOCK_MONOTONIC`, `CLOCK_PROCESS_CPUTIME_ID`, `CLOCK_THREAD_CPUTIME_ID`, `CLOCK_MONOTONIC_RAW`, and `CLOCK_BOOTTIME`.

## Clock API

| Signature | Description |
|---|---|
| `clockGetTimeNs(int clockId)` | Clock time in nanoseconds |
| `clockGetTime(int clockId)` | Clock time in seconds as `double` |
| `clockGetRes(int clockId)` | Clock resolution in seconds |
| `time()` / `timeNs()` | Wall-clock time |
| `monotonic()` / `monotonicNs()` | Monotonic clock |
| `perfCounter()` / `perfCounterNs()` | High-resolution monotonic counter |
| `processTime()` / `processTimeNs()` | Process CPU time |
| `threadTime()` / `threadTimeNs()` | Thread CPU time |
| `sleep(double seconds)` | Suspend current thread |

## Calendar API

- `isLeapYear(int year)`
- `daysInMonth(int year, int month)`
- `daysFromCivil(int year, int month, int day)`
- `gmtime(double seconds = sentinel)` and `localtime(double seconds = sentinel)`: return broken-down time arrays.
- `timegm(Array tm)` and `mktime(Array tm)`: convert broken-down UTC/local time to timestamp.
- `tzset()`, `timezone()`, `altzone()`, `daylight()`, `tzname()`: timezone data.
- `asctime(Array tm)`, `ctime(double seconds = sentinel)`: formatted date/time.
- `strftime(String format, Array tm)`: format time.
- `strptime(String text, String format)`: parse time text.

The `tm` field indices are exposed as `TM_YEAR`, `TM_MON`, `TM_MDAY`, `TM_HOUR`, `TM_MIN`, `TM_SEC`, `TM_WDAY`, `TM_YDAY`, and `TM_ISDST`.

## Example

```cbg
long start = Time.perfCounterNs();
Time.sleep(0.01);
long elapsed = Time.perfCounterNs() - start;
```

## Platform note

The implementation calls POSIX clock and time functions (`clock_gettime`, `nanosleep`, `localtime_r`, etc.) through `Unsafe.syscall_C`. The current source therefore has a POSIX/Linux dependency; Windows support for this module is not established by the source as written.
