/*****************************************************
 * Copyright Grégory Mounié 2008-2015                *
 *           Simon Nieuviarts 2002-2009              *
 * This code is distributed under the GLPv3 licence. *
 * Ce code est distribué sous la licence GPLv3+.     *
 *****************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <sys/resource.h>

#include "variante.h"
#include "readcmd.h"

#ifndef VARIANTE
#error "Variante non définie !!"
#endif

/* Exécute une ligne de commande déjà analysée (builtins, pipes, redirections). */
static int run_cmdline(struct cmdline *l, const char *ligne_brute);

#if USE_GUILE == 1
#include <libguile.h>

/* Appelée depuis Scheme : (executer "ls | wc -l") */
int question6_executer(char *line)
{
	char *line_copy = strdup(line);
	/* parsecmd libère line */
	struct cmdline *l = parsecmd(&line);
	if (l && !l->err)
		run_cmdline(l, line_copy);
	else if (l && l->err)
		printf("error: %s\n", l->err);
	free(line_copy);
	return 0;
}

SCM executer_wrapper(SCM x)
{
	return scm_from_int(question6_executer(scm_to_locale_stringn(x, 0)));
}
#endif

/* ------------------------------------------------------------------ */
/* Gestion des processus en arrière-plan                              */
/* ------------------------------------------------------------------ */

/*
 * Un job correspond à une ligne de commande lancée avec '&'.
 * Une ligne peut contenir un pipeline : on garde donc tous les PID
 * et le job n'est terminé que lorsque tous ses processus le sont.
 */
typedef struct job {
	pid_t *pids;
	int nb_pids;
	int restants;               /* processus pas encore terminés */
	char *cmd_name;
	struct timeval start_time;
	struct job *next;
} job;

static job *liste_jobs = NULL;
/* Jobs terminés, libérés par le programme principal (free n'est pas
   utilisable dans un traitant de signal). */
static job *jobs_termines = NULL;

/*
 * La liste est modifiée à la fois par le programme principal et par le
 * traitant de SIGCHLD : on masque SIGCHLD pendant les accès du programme
 * principal pour éviter les accès concurrents.
 */
static void bloquer_sigchld(sigset_t *ancien)
{
	sigset_t masque;
	sigemptyset(&masque);
	sigaddset(&masque, SIGCHLD);
	sigprocmask(SIG_BLOCK, &masque, ancien);
}

static void restaurer_masque(const sigset_t *ancien)
{
	sigprocmask(SIG_SETMASK, ancien, NULL);
}

static void add_job(const pid_t *pids, int nb_pids, const char *cmd_name)
{
	if (nb_pids <= 0)
		return;
	job *j = malloc(sizeof(job));
	if (!j) {
		perror("malloc job");
		return;
	}
	j->pids = malloc(nb_pids * sizeof(pid_t));
	if (!j->pids) {
		perror("malloc job");
		free(j);
		return;
	}
	memcpy(j->pids, pids, nb_pids * sizeof(pid_t));
	j->nb_pids = nb_pids;
	j->restants = nb_pids;
	j->cmd_name = strdup(cmd_name);
	gettimeofday(&j->start_time, NULL);
	j->next = liste_jobs;
	liste_jobs = j;
}

static void free_job(job *j)
{
	free(j->pids);
	free(j->cmd_name);
	free(j);
}

/* Durée écoulée en millisecondes depuis le lancement du job. */
static long duree_job_ms(const job *j)
{
	struct timeval fin;
	gettimeofday(&fin, NULL);
	return (fin.tv_sec - j->start_time.tv_sec) * 1000L +
	       (fin.tv_usec - j->start_time.tv_usec) / 1000L;
}

static void liberer_jobs_termines(void)
{
	sigset_t ancien;
	bloquer_sigchld(&ancien);
	while (jobs_termines) {
		job *j = jobs_termines;
		jobs_termines = j->next;
		free_job(j);
	}
	restaurer_masque(&ancien);
}

/*
 * Variante "temps de calcul" : à la terminaison d'un job en arrière-plan,
 * on affiche le temps écoulé. Le traitant n'attend que les PID des jobs
 * (jamais waitpid(-1)) pour ne pas voler la terminaison des commandes
 * au premier plan, qui sont attendues par run_cmdline.
 */
static void gestion_signaux(int sig)
{
	(void)sig;
	int status;
	job *prev = NULL;
	job *curr = liste_jobs;

	while (curr) {
		for (int i = 0; i < curr->nb_pids; i++) {
			if (curr->pids[i] > 0 &&
			    waitpid(curr->pids[i], &status, WNOHANG) > 0) {
				curr->pids[i] = -1;
				curr->restants--;
			}
		}
		job *suivant = curr->next;
		if (curr->restants == 0) {
			long ms = duree_job_ms(curr);
			char msg[256];
			int n = snprintf(msg, sizeof(msg),
					 "\n[terminé] %s (temps écoulé : %ld.%03ld s)\n",
					 curr->cmd_name, ms / 1000, ms % 1000);
			if (n > 0)
				write(STDOUT_FILENO, msg, (size_t)n < sizeof(msg) ? (size_t)n : sizeof(msg) - 1);
			if (prev)
				prev->next = suivant;
			else
				liste_jobs = suivant;
			curr->next = jobs_termines;
			jobs_termines = curr;
		} else {
			prev = curr;
		}
		curr = suivant;
	}
}

static void print_jobs(void)
{
	sigset_t ancien;
	bloquer_sigchld(&ancien);
	int ind = 0;
	for (job *curr = liste_jobs; curr; curr = curr->next, ind++)
		printf("[%d] %d %s\n", ind, curr->pids[curr->nb_pids - 1], curr->cmd_name);
	restaurer_masque(&ancien);
}

/* ------------------------------------------------------------------ */
/* Limitation du temps de calcul (builtin ulimit)                     */
/* ------------------------------------------------------------------ */

static int limit_soft = -1;
static int limit_hard = -1;

static void ulimit_builtin(char **args)
{
	if (!args[1]) {
		if (limit_soft < 0)
			printf("Pas de limite de temps de calcul\n");
		else
			printf("Limite du temps de calcul : soft %ds hard %ds\n",
			       limit_soft, limit_hard);
		return;
	}
	int x = atoi(args[1]);
	if (x <= 0) {
		fprintf(stderr, "ulimit: valeur invalide '%s'\n", args[1]);
		return;
	}
	limit_soft = x;
	limit_hard = x + 5;
	printf("Limite du temps de calcul : soft %ds hard %ds\n", limit_soft, limit_hard);
}

/* ------------------------------------------------------------------ */
/* Exécution : pipes multiples, redirections, arrière-plan            */
/* ------------------------------------------------------------------ */

/* Code exécuté par chaque fils avant execvp. Ne retourne jamais. */
static void executer_fils(struct cmdline *l, int i, int ncmd, int pipes[][2])
{
	if (i > 0) /* lecture depuis le pipe précédent */
		dup2(pipes[i - 1][0], STDIN_FILENO);
	if (i < ncmd - 1) /* écriture vers le pipe suivant */
		dup2(pipes[i][1], STDOUT_FILENO);

	if (i == 0 && l->in) { /* redirection de l'entrée */
		int fd = open(l->in, O_RDONLY);
		if (fd < 0) {
			perror(l->in);
			_exit(EXIT_FAILURE);
		}
		dup2(fd, STDIN_FILENO);
		close(fd);
	}
	if (i == ncmd - 1 && l->out) { /* redirection de la sortie */
		int fd = open(l->out, O_WRONLY | O_CREAT | O_TRUNC, 0644);
		if (fd < 0) {
			perror(l->out);
			_exit(EXIT_FAILURE);
		}
		dup2(fd, STDOUT_FILENO);
		close(fd);
	}

	for (int j = 0; j < ncmd - 1; j++) {
		close(pipes[j][0]);
		close(pipes[j][1]);
	}

	if (limit_soft >= 0) {
		struct rlimit limites = {.rlim_cur = limit_soft, .rlim_max = limit_hard};
		if (setrlimit(RLIMIT_CPU, &limites) != 0)
			perror("setrlimit");
	}

	char **cmd = l->seq[i];
	execvp(cmd[0], cmd);
	/* execvp ne retourne qu'en cas d'erreur */
	perror(cmd[0]);
	_exit(127);
}

static int execute_cmdline(struct cmdline *l, const char *ligne_brute)
{
	int ncmd = 0;
	while (l->seq[ncmd])
		ncmd++;
	if (ncmd == 0)
		return 0;

	int pipes[ncmd > 1 ? ncmd - 1 : 1][2];
	for (int i = 0; i < ncmd - 1; i++) {
		if (pipe(pipes[i]) < 0) {
			perror("pipe");
			for (int j = 0; j < i; j++) {
				close(pipes[j][0]);
				close(pipes[j][1]);
			}
			return -1;
		}
	}

	/* SIGCHLD masqué jusqu'à l'enregistrement du job : un fils très court
	   ne doit pas se terminer avant d'être dans la liste. */
	sigset_t ancien;
	bloquer_sigchld(&ancien);

	pid_t pids[ncmd];
	int lances = 0;
	for (int i = 0; i < ncmd; i++) {
		pid_t p = fork();
		if (p < 0) {
			perror("fork");
			break;
		}
		if (p == 0) {
			restaurer_masque(&ancien);
			executer_fils(l, i, ncmd, pipes);
		}
		pids[i] = p;
		lances++;
	}

	/* Le père ferme toutes ses extrémités de pipe */
	for (int i = 0; i < ncmd - 1; i++) {
		close(pipes[i][0]);
		close(pipes[i][1]);
	}

	if (l->bg) {
		add_job(pids, lances, ligne_brute);
		restaurer_masque(&ancien);
		return 0;
	}

	restaurer_masque(&ancien);
	int status;
	for (int i = 0; i < lances; i++)
		waitpid(pids[i], &status, 0);
	return 0;
}

/* Builtins (jobs, ulimit) puis commandes externes. */
static int run_cmdline(struct cmdline *l, const char *ligne_brute)
{
	if (!l->seq[0])
		return 0;
	if (strcmp(l->seq[0][0], "jobs") == 0) {
		print_jobs();
		return 0;
	}
	if (strcmp(l->seq[0][0], "ulimit") == 0) {
		ulimit_builtin(l->seq[0]);
		return 0;
	}
	return execute_cmdline(l, ligne_brute);
}

void terminate(char *line)
{
#if USE_GNU_READLINE == 1
	/* rl_clear_history() does not exist yet in centOS 6 */
	clear_history();
#endif
	if (line)
		free(line);
	printf("exit\n");
	exit(0);
}

int main(void)
{
	printf("Variante %d: %s\n", VARIANTE, VARIANTE_STRING);

#if USE_GUILE == 1
	scm_init_guile();
	/* register "executer" function in scheme */
	scm_c_define_gsubr("executer", 1, 0, 0, executer_wrapper);
#endif

	struct sigaction signaux;
	signaux.sa_handler = gestion_signaux;
	sigemptyset(&signaux.sa_mask);
	signaux.sa_flags = SA_RESTART; /* relance les appels système interrompus */
	sigaction(SIGCHLD, &signaux, NULL);

	while (1) {
		struct cmdline *l;
		char *line = 0;
		char *prompt = "ensishell>";

		liberer_jobs_termines();

		/* Readline use some internal memory structure that
		   can not be cleaned at the end of the program. Thus
		   one memory leak per command seems unavoidable yet */
		line = readline(prompt);
		if (line == 0 || !strcmp(line, "exit")) {
			terminate(line);
		}

#if USE_GNU_READLINE == 1
		add_history(line);
#endif

#if USE_GUILE == 1
		/* The line is a scheme command */
		if (line[0] == '(') {
			char catchligne[strlen(line) + 256];
			sprintf(catchligne,
				"(catch #t (lambda () %s) (lambda (key . parameters) (display \"mauvaise expression/bug en scheme\n\")))",
				line);
			scm_eval_string(scm_from_locale_string(catchligne));
			free(line);
			continue;
		}
#endif

		/* parsecmd libère line et la met à 0 : on garde une copie
		   pour l'affichage de la commande dans "jobs" */
		char *ligne = strdup(line);
		l = parsecmd(&line);

		/* If input stream closed, normal termination */
		if (!l) {
			free(ligne);
			terminate(0);
		}

		if (l->err) {
			/* Syntax error, read another command */
			printf("error: %s\n", l->err);
			free(ligne);
			continue;
		}

		run_cmdline(l, ligne);
		free(ligne);
	}
}
