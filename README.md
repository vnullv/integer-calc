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
fact	::= ('+' | '-'), fact | power
power	::= atom, ['^', fact]
atom	::= integer | '(', expr, ')'
```
