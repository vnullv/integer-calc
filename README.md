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
term	::= factor, { ('*'|'/'|'%'), factor }
factor	::= ('+' | '-'), factor | power
power	::= atom, ['^', factor]
atom	::= integer | '(', expr, ')'
```
