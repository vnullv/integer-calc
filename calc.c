/* see LICENSE */
#define _POSIX_C_SOURCE	200809L

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WHITESP	" \f\n\r\t\v"
#define SYMBOLS	"+-*/%()^"

static long long	parseexpr(char **);
static long long	parseterm(char **);
static long long	parsepower(char **);
static long long	parsefactor(char **);

static char *		getinput(void);

static int		peek(char **, char *);
static int		nexttok(char **, char **, char **);
static long long	toktonum(char *, char *);
static void		reporterr(char *, ...);

/* If the result of the operation is legal and is representable as long long,
 * save its result in the out parameter and return true; otherwise, return
 * false. */
static int		lladdok(long long, long long, long long *);
static int		llsubok(long long, long long, long long *);
static int		llmulok(long long, long long, long long *);
static int		lldivok(long long, long long, long long *);
static int		llmodok(long long, long long, long long *);
static int		llpow(long long, long long, long long *);

static int waserr;

/* Simple recursive-descent integer calculator. */
int
main(void)
{
	long long res;
	char *p;

	printf("Integer calculator\n");
	while ((p = getinput())) {
		p += strspn(p, WHITESP);
		if (!*p)
			continue;

		waserr = 0;
		res = parseexpr(&p);

		if (*p)
			reporterr("trailing chars at end of expression: %s", p);
		else if (!waserr)
			printf("%lld\n", res);
	}

	return 0;
}

static long long
parseexpr(char **ps)
{
	long long lhs, rhs;
	int op;

	lhs = parseterm(ps);
	while (peek(ps, "+-")) {
		op = nexttok(ps, 0, 0);
		rhs = parseterm(ps);

		if (op == '+') {
			if (!lladdok(lhs, rhs, &lhs))
				reporterr("addition overflow");
		} else {
			if (!llsubok(lhs, rhs, &lhs))
				reporterr("subtraction overflow");
		}
	}

	return lhs;
}

static long long
parseterm(char **ps)
{
	long long lhs, rhs;
	int op;

	lhs = parsefactor(ps);
	while (peek(ps, "*/%")) {
		op = nexttok(ps, 0, 0);
		rhs = parsefactor(ps);

		if (op == '*') {
			if (!llmulok(lhs, rhs, &lhs))
				reporterr(
				    "multiplication error: result not "
				    "representable");
		} else if (op == '/') {
			if (!lldivok(lhs, rhs, &lhs))
				reporterr("division error: %s",
				    !rhs ? "division by zero"
				    : "unrepresentable result");
		} else {
			if (!llmodok(lhs, rhs, &lhs))
				reporterr("modulo error: %s",
				    !rhs ? "modulo by zero"
				    : "unrepresentable result");
		}
	}

	return lhs;
}

static long long
parsefactor(char **ps)
{
	long long fact;

	if (peek(ps, "+-")) {
		if (nexttok(ps, 0, 0) == '+')
			return parsefactor(ps);
		else {
			if ((fact = parsefactor(ps)) == LLONG_MIN) {
				reporterr(
				    "unary minus: result not representable");
				fact = 0;
			}

			return -fact;
		}
	}

	return parsepower(ps);
}

static long long
parsepower(char **ps)
{
	long long lhs, e;
	char *t, *et;

	switch (nexttok(ps, &t, &et)) {
	case 'n':
		lhs = toktonum(t, et);
		break;
	case '(':
		lhs = parseexpr(ps);
		if (nexttok(ps, 0, 0) != ')')
			reporterr("expected ')'");
		break;
	default:
		if (et == t)
			reporterr("syntax error: unexpected EOF");
		else
			reporterr("syntax error: invalid token %.*s",
			    (int)(et-t), t);
		lhs = 0;
		break;
	}

	if (peek(ps, "^")) {
		nexttok(ps, 0, 0);
		e = parsefactor(ps);
		if (!llpow(lhs, e, &lhs))
			reporterr("exponentiation error: %s",
			    (e < 0 && !lhs) ? "zero raised to negative power"
			    : "result not representable");
	}
	return lhs;
}

static char *
getinput(void)
{
	static char	*p;
	static size_t	 psiz;

	fputs("> ", stdout);
	if (fflush(stdout)) {
		perror("output error");
		exit(1);
	}

	if (getline(&p, &psiz, stdin) == -1)
		return 0;
	p[strcspn(p, "\n")] = 0;
	return p;
}

static int
peek(char **ps, char *toks)
{
	*ps += strspn(*ps, WHITESP);
	return **ps && strchr(toks, (unsigned char)**ps);
}

static int
nexttok(char **ps, char **t, char **et)
{
	int	 ret;
	char	*s;

	s = *ps + strspn(*ps, WHITESP);
	if (t)
		*t = s;

	ret = (unsigned char)*s;
	if (*s) {
		if (strchr(SYMBOLS, (unsigned char)*s))
			++s;
		else {
			/* Lazy check. Invalid numbers will be handled later. */
			ret = isdigit((unsigned char)*s) ? 'n' : 'i';
			s += strcspn(s, WHITESP SYMBOLS);
		}
	}

	if (et)
		*et = s;

	*ps = s + strspn(s, WHITESP);
	return ret;
}

static long long
toktonum(char *t, char *et)
{
	long long n;
	char *ep;

	errno = 0;
	n = strtoll(t, &ep, 10);
	if (errno) {
		reporterr("invalid number: %*s: %s",
		    (int)(et-t), t, strerror(errno));
		return 0;
	}
	if (ep != et) {
		reporterr("invalid number: %.*s", (int)(et-t), t);
		return 0;
	}

	return n;
}

static void
reporterr(char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vfprintf(stderr, fmt, ap);
	va_end(ap);
	fputs("\n\a", stderr);
	waserr = 1;
}

static int
llpow(long long b, long long e, long long *out)
{
	long long n;

	if (e < 0) {
		if (!b)
			return 0;

		if (b == 1 || b == -1)
			*out = (b == -1 && e & 1) ? -1 : 1;
		else
			*out = 0;
		return 1;
	}
	if (e == 0) {
		*out = 1;
		return 1;
	}

	n = 1;
	for (;;) {
		if ((e & 1) && !llmulok(n, b, &n))
			return 0;

		e >>= 1;
		if (!e)
			break;

		if (!llmulok(b, b, &b))
			return 0;
	}

	*out = n;
	return 1;
}

static int
llmulok(long long a, long long b, long long *out)
{
	if (a > 0) {
		if (b > 0) {
			if (a > LLONG_MAX / b) return 0;
		} else {
			if (b < LLONG_MIN / a) return 0;
		}
	} else {
		if (b > 0) {
			if (a < LLONG_MIN / b) return 0;
		} else {
			if (a && b < LLONG_MAX / a) return 0;
		}
	}

	*out = a * b;
	return 1;
}

static int
lldivok(long long a, long long b, long long *out)
{
	if (b == 0 || (a == LLONG_MIN && b == -1))
		return 0;
	*out = a / b;
	return 1;
}

static int
llmodok(long long a, long long b, long long *out)
{
	if (b == 0 || (a == LLONG_MIN && b == -1))
		return 0;
	*out = a % b;
	return 1;
}

static int
lladdok(long long a, long long b, long long *out)
{
	if ((b > 0 && a > LLONG_MAX - b) ||
	    (b < 0 && a < LLONG_MIN - b))
		return 0;
	*out = a + b;
	return 1;
}

static int
llsubok(long long a, long long b, long long *out)
{
	if ((b > 0 && a < LLONG_MIN + b) ||
	    (b < 0 && a > LLONG_MAX + b))
		return 0;
	*out = a - b;
	return 1;
}
