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
static long long	parsefact(char **);

static char *		getinput(void);

static int		peek(char **, char *);
static int		nexttok(char **, char **, char **);
static long long	toktonum(char *, char *);
static void		reporterr(char *, ...);

static int		lladdok(long long, long long, long long *);
static int		llsubok(long long, long long, long long *); 
static int		llmulok(long long, long long, long long *);
static int		lldivok(long long, long long, long long *);
static int		llmodok(long long, long long, long long *);
static long long	llpow(long long, long long, long long *);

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
			fprintf(stderr, "trailing chars: %s\n", p);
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
		switch (op) {
		case '+':
			if (!lladdok(lhs, rhs, &lhs))
				reporterr("addition overflow");
			break;
		case '-':
			if (!llsubok(lhs, rhs, &lhs))
				reporterr("subtraction overflow");
			break;
		}
	}

	return lhs;
}

static long long
parseterm(char **ps)
{
	long long lhs, rhs;
	int op;

	lhs = parsefact(ps);
	while (peek(ps, "*/%")) {
		op = nexttok(ps, 0, 0);
		rhs = parsefact(ps);

		switch (op) {
		case '*':
			if (!llmulok(lhs, rhs, &lhs))
				reporterr("multiplication overflow");
			break;
		case '/':
			if (!lldivok(lhs, rhs, &lhs))
				reporterr("overflow or division by zero");
			break;
		case '%':
			if (!llmodok(lhs, rhs, &lhs))
				reporterr("overflow or division by zero");
			break;
		}
	}

	return lhs;
}

static long long
parsefact(char **ps)
{
	long long fact;

	if (peek(ps, "+-")) {
		if (nexttok(ps, 0, 0) == '+')
			return parsefact(ps);
		else {
			if ((fact = parsefact(ps)) == LLONG_MIN) {
				reporterr(
				    "unary minus of %lld cannot be represented",
				    fact);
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
	long long lhs;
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
		reporterr("syntax error: invalid token %.*s", (int)(et-t), t);
		lhs = 0;
		break;
	}

	if (peek(ps, "^")) {
		nexttok(ps, 0, 0);
		if (!llpow(lhs, parsefact(ps), &lhs))
			reporterr("exponentation error");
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
		reporterr("bad number: %.*s: %s",
		    (int)(et-t), t, strerror(errno));
		return 0;
	}
	if (ep != et) {
		reporterr("trailing chars: %.*s", (int)(et-ep), ep);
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

static long long
llpow(long long b, long long e, long long *out)
{
	*out = 1;

	if (e < 0) {
		if (!b)
			return 0;

		if (b == -1)
			*out = (e & 1) ? -1 : 1;
		else
			*out = 0;
		return 1;
	}
	if (e == 0)
		return 1;

	for (;;) {
		if (e & 1)
			if (!llmulok(*out, b, out))
				return 0;

		e >>= 1;
		if (!e)
			break;

		if (!llmulok(b, b, &b))
			return 0;
	}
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
