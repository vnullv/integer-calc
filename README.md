# Integer calculator

## Building
```bash
make
```

## Running
```bash
make run
```

## Grammar
```
expr	::= term, { ('+'|'-'), term }
term	::= fact, { ('*'|'/'|'%'), fact }
fact	::= integer | '+', fact | '-', fact | '(', expr, ')'
```
