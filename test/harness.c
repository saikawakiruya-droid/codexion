#define _GNU_SOURCE
#include "harness.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static char	*slurp(FILE *f, size_t *len)
{
	long	size;
	char	*buf;

	fflush(f);
	fseek(f, 0, SEEK_END);
	size = ftell(f);
	if (size < 0)
		size = 0;
	rewind(f);
	buf = malloc((size_t)size + 1);
	if (!buf)
		return (NULL);
	*len = fread(buf, 1, (size_t)size, f);
	buf[*len] = '\0';
	return (buf);
}

int	run_prog(const char *bin, char **args, int timeout_s, t_run *r)
{
	FILE	*out;
	FILE	*err;
	char	*argv[16];
	int		argc;
	int		wst;
	pid_t	pid;

	memset(r, 0, sizeof(*r));
	r->status = -1;
	argv[0] = (char *)bin;
	argc = 0;
	while (args[argc] && argc < 14)
	{
		argv[argc + 1] = args[argc];
		argc++;
	}
	argv[argc + 1] = NULL;
	out = tmpfile();
	err = tmpfile();
	if (!out || !err)
		return (-1);
	pid = fork();
	if (pid < 0)
		return (-1);
	if (pid == 0)
	{
		dup2(fileno(out), 1);
		dup2(fileno(err), 2);
		alarm((unsigned)timeout_s);
		execv(bin, argv);
		_exit(127);
	}
	waitpid(pid, &wst, 0);
	if (WIFEXITED(wst))
		r->status = WEXITSTATUS(wst);
	else if (WIFSIGNALED(wst))
	{
		r->status = 128 + WTERMSIG(wst);
		r->timed_out = (WTERMSIG(wst) == SIGALRM);
	}
	r->out = slurp(out, &r->out_len);
	r->err = slurp(err, &r->err_len);
	fclose(out);
	fclose(err);
	if (!r->out || !r->err)
		return (-1);
	return (0);
}

void	run_free(t_run *r)
{
	free(r->out);
	free(r->err);
	r->out = NULL;
	r->err = NULL;
}

int	split_words(char *line, char **argv, int max)
{
	int		n;
	char	*save;
	char	*tok;

	n = 0;
	tok = strtok_r(line, " ", &save);
	while (tok && n < max - 1)
	{
		argv[n++] = tok;
		tok = strtok_r(NULL, " ", &save);
	}
	argv[n] = NULL;
	return (n);
}

void	case_from_args(char **a, t_case *c)
{
	c->n = atoi(a[0]);
	c->ttb = atoi(a[1]);
	c->tc = atoi(a[2]);
	c->td = atoi(a[3]);
	c->tr = atoi(a[4]);
	c->req = atoi(a[5]);
	c->cd = atoi(a[6]);
	c->edf = (strcmp(a[7], "edf") == 0);
}
