
#include <bits/stdc++.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>
#include <termios.h>
#include <pwd.h>
using namespace std;

// ------------------------ Globals ------------------------
static int shell_terminal;
static pid_t shell_pgid;
static struct termios shell_tmodes;
static bool shell_is_interactive = false;

enum JobState { RUNNING, STOPPED, DONE };

struct Command {
    vector<string> args;
    string infile, outfile;
    bool append = false;
};

struct Job {
    int id;
    vector<Command> pipeline;
    bool background = false;
    pid_t pgid = 0;
    JobState state = RUNNING;
    string cmdline;
};

static vector<Job> jobs;
static int next_job_id = 1;

// ------------------------ Helpers ------------------------
string trim(const string &s) {
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a])) ++a;
    while (b > a && isspace((unsigned char)s[b-1])) --b;
    return s.substr(a, b - a);
}

vector<string> split_tokens(const string &s) {
    vector<string> res;
    string cur;
    bool in_single = false, in_double = false;
    for (char c : s) {
        if (c == '\'' && !in_double) { in_single = !in_single; continue; }
        if (c == '"' && !in_single) { in_double = !in_double; continue; }
        if (!in_single && !in_double && isspace((unsigned char)c)) {
            if (!cur.empty()) { res.push_back(cur); cur.clear(); }
        } else cur.push_back(c);
    }
    if (!cur.empty()) res.push_back(cur);
    return res;
}

// ------------------------ Parsing ------------------------
Job parse_line(string line) {
    Job job;
    job.id = -1;
    job.cmdline = line = trim(line);
    if (line.empty()) return job;

    if (line.back() == '&') {
        job.background = true;
        line.pop_back();
        line = trim(line);
    }

    vector<string> parts;
    string cur;
    bool in_single = false, in_double = false;
    for (char c : line) {
        if (c == '\'' && !in_double) { in_single = !in_single; cur.push_back(c); continue; }
        if (c == '"' && !in_single) { in_double = !in_double; cur.push_back(c); continue; }
        if (!in_single && !in_double && c == '|') {
            parts.push_back(trim(cur)); cur.clear();
        } else cur.push_back(c);
    }
    if (!cur.empty()) parts.push_back(trim(cur));

    for (auto &p : parts) {
        auto toks = split_tokens(p);
        if (toks.empty()) continue;
        Command cmd;
        for (size_t i = 0; i < toks.size(); ++i) {
            if (toks[i] == "<" && i+1 < toks.size()) cmd.infile = toks[++i];
            else if (toks[i] == ">" && i+1 < toks.size()) { cmd.outfile = toks[++i]; cmd.append = false; }
            else if (toks[i] == ">>" && i+1 < toks.size()) { cmd.outfile = toks[++i]; cmd.append = true; }
            else cmd.args.push_back(toks[i]);
        }
        job.pipeline.push_back(cmd);
    }
    return job;
}

// ------------------------ Job helpers ------------------------
Job* add_job(Job &&j) { j.id = next_job_id++; jobs.push_back(move(j)); return &jobs.back(); }
void remove_done_jobs() { jobs.erase(remove_if(jobs.begin(), jobs.end(), [](const Job &j){ return j.state == DONE; }), jobs.end()); }
Job* find_job(int id) { for (auto &j: jobs) if (j.id == id) return &j; return nullptr; }
void print_jobs() {
    for (auto &j : jobs)
        cout << "[" << j.id << "] (" << j.pgid << ") "
             << (j.state == RUNNING ? "Running" : j.state == STOPPED ? "Stopped" : "Done")
             << "\t" << j.cmdline << "\n";
}

// ------------------------ Builtins ------------------------
bool run_builtin(Job &job) {
    if (job.pipeline.size() != 1) return false;
    Command &cmd = job.pipeline[0];
    if (cmd.args.empty()) return false;
    string name = cmd.args[0];

    if (name == "cd") {
        const char *dir = cmd.args.size() > 1 ? cmd.args[1].c_str() : getenv("HOME");
        if (chdir(dir) < 0) perror("cd");
        return true;
    } else if (name == "exit") {
        for (auto &j : jobs)
            if (j.state == RUNNING) kill(-j.pgid, SIGTERM);
        exit(0);
    } else if (name == "pwd") {
        char cwd[4096];
        if (getcwd(cwd, sizeof(cwd))) cout << cwd << "\n";
        else cout << "?\n";
        return true;
    } else if (name == "jobs") {
        print_jobs();
        return true;
    }
    return false;
}

// ------------------------ Execution ------------------------
void launch_job(Job &job) {
    size_t n = job.pipeline.size();
    vector<int> pipefds;
    for (size_t i = 0; i + 1 < n; ++i) {
        int fds[2];
        if (pipe(fds) == -1) {
            perror("pipe");
            // close any already-created fds
            for (int fd : pipefds) close(fd);
            return;
        }
        pipefds.push_back(fds[0]);
        pipefds.push_back(fds[1]);
    }

    Job *jptr = add_job(Job(job));
    vector<pid_t> pids;

    for (size_t i = 0; i < n; ++i) {
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            // cleanup: try to kill already forked children
            for (pid_t p: pids) kill(p, SIGTERM);
            for (int fd : pipefds) close(fd);
            jptr->state = DONE;
            return;
        }
        if (pid == 0) {
            if (i == 0) setpgid(0, 0);
            else setpgid(0, jptr->pgid);

            if (!jptr->background) tcsetpgrp(shell_terminal, getpgrp());

            signal(SIGINT, SIG_DFL);
            signal(SIGTSTP, SIG_DFL);
            signal(SIGQUIT, SIG_DFL);

            if (i == 0 && !jptr->pipeline[i].infile.empty()) {
                int fd = open(jptr->pipeline[i].infile.c_str(), O_RDONLY);
                if (fd < 0) { perror("open infile"); exit(1); }
                dup2(fd, STDIN_FILENO); close(fd);
            } else if (i > 0) {
                int readfd = pipefds[(i-1)*2];
                dup2(readfd, STDIN_FILENO);
            }

            if (i + 1 == n && !jptr->pipeline[i].outfile.empty()) {
                int flags = O_WRONLY | O_CREAT | (jptr->pipeline[i].append ? O_APPEND : O_TRUNC);
                int fd = open(jptr->pipeline[i].outfile.c_str(), flags, 0644);
                if (fd < 0) { perror("open outfile"); exit(1); }
                dup2(fd, STDOUT_FILENO); close(fd);
            } else if (i + 1 < n) {
                int writefd = pipefds[i*2 + 1];
                dup2(writefd, STDOUT_FILENO);
            }

            for (int fd : pipefds) close(fd);

            vector<char*> argv;
            for (auto &a : jptr->pipeline[i].args) argv.push_back((char*)a.c_str());
            argv.push_back(nullptr);
            if (argv.empty() || argv[0] == nullptr) exit(0);
            execvp(argv[0], argv.data());
            perror("execvp");
            exit(127);
        } else {
            if (i == 0) jptr->pgid = pid;
            setpgid(pid, jptr->pgid);
            pids.push_back(pid);
        }
    }
    for (int fd : pipefds) close(fd);

    if (jptr->background) {
        cout << "[" << jptr->id << "] " << jptr->pgid << "\n";
        return;
    }

    tcsetpgrp(shell_terminal, jptr->pgid);
    int status = 0;
    // wait for process group; loop to handle WUNTRACED
    while (true) {
        pid_t w = waitpid(-jptr->pgid, &status, WUNTRACED);
        if (w == -1) break;
        if (WIFSTOPPED(status)) {
            jptr->state = STOPPED;
            break;
        }
        if (WIFEXITED(status) || WIFSIGNALED(status)) {
            // check if any processes left in pgid
            if (kill(-jptr->pgid, 0) == -1 && errno == ESRCH) {
                jptr->state = DONE;
                break;
            }
        }
    }

    tcsetpgrp(shell_terminal, shell_pgid);
    remove_done_jobs();
}

// ------------------------ Init ------------------------
void init_shell() {
    shell_terminal = STDIN_FILENO;
    shell_is_interactive = isatty(shell_terminal);
    if (shell_is_interactive) {
        while (tcgetpgrp(shell_terminal) != (shell_pgid = getpgrp())) kill(-shell_pgid, SIGTTIN);
        shell_pgid = getpid();
        if (setpgid(shell_pgid, shell_pgid) < 0) perror("setpgid");
        tcsetpgrp(shell_terminal, shell_pgid);
        if (tcgetattr(shell_terminal, &shell_tmodes) < 0) perror("tcgetattr");
    }
}

// ------------------------ Main Loop ------------------------
int main() {
    init_shell();
    string line;

    while (true) {
        char cwd[1024];
        if (getcwd(cwd, sizeof(cwd)) != nullptr) cout << "\033[1;32m" << cwd << "\033[0m$ ";
        else cout << "?$ ";
        cout.flush();

        if (!getline(cin, line)) break;
        if (line.empty()) continue;

        Job job = parse_line(line);
        if (job.pipeline.empty()) continue;
        if (run_builtin(job)) continue;
        launch_job(job);
    }

    cout << "\nExiting shell\n";
    return 0;
}
