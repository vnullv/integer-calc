/* see LICENSE */
#define _POSIX_C_SOURCE	200809L

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WHITESP	" \f\n\r\t\v"
#define SYMBOLS	"+-*/%()"

static char *		getinput(void);

static int		peek(char **, char *);
static int		nexttok(char **, char **, char **);
static long long	toktonum(char *, char *);

static long long	parseexpr(char **);
static long long	parseterm(char **);
static long long	parsefact(char **);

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

static char *
getinput(void)
{
	static char *p;
	static size_t ps;

	fputs("> ", stdout);
	if (fflush(stdout)) {
		perror("output error");
		exit(1);
	}

	if (getline(&p, &ps, stdin) == -1)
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
		perror("parse error");
		waserr = 1;
		return 0;
	} else if (ep != et) {
		fprintf(stderr, "trailing chars: %.*s\n", (int)(et-ep), ep);
		waserr = 1;
		return 0;
	}

	return n;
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
		if (op == '+')
			lhs += rhs;
		else
			lhs -= rhs;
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

		if (op == '*')
			lhs *= rhs;
		else {
			if (rhs == 0) {
				fprintf(stderr, "division by zero\n");
				waserr = 1;
				return 0;
			}
			lhs = op == '/' ? lhs / rhs : lhs % rhs;
		}
	}

	return lhs;
}

static long long
parsefact(char **ps)
{
	long long ret;
	char *t, *et;

	switch (nexttok(ps, &t, &et)) {
	case 'n':
		return toktonum(t, et);
	case '+':
		return parsefact(ps);
	case '-':
		return -parsefact(ps);
	case '(':
		ret = parseexpr(ps);
		if (nexttok(ps, 0, 0) != ')') {
			fprintf(stderr, "expected ')'\n");
			waserr = 1;
			return 0;
		}
		return ret;
	default:
		fprintf(stderr, "syntax error\n");
		waserr = 1;
		return 0;
	}
}
