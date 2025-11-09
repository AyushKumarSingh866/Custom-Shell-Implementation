📖 Overview

This project is a custom Linux shell written in C++ that replicates many key features of traditional Unix shells like bash.
It allows users to execute external commands, handle pipes, input/output redirection, and manage background jobs — all through a clean command-line interface.

This project was developed as part of the Capstone Project Assignment to demonstrate system-level programming and process management in Linux.

🚀 Features

Execute Linux commands (ls, cat, grep, etc.)

Piping (|) between multiple commands

Input/Output redirection (>, >>, <)

Background processes using &

Job control commands:

jobs — list all background/stopped jobs

fg %<id> — bring job to foreground

bg %<id> — resume job in background

Built-in commands:

cd, pwd, exit

Signal handling for:

Ctrl+C → terminate foreground job

Ctrl+Z → suspend foreground job

Colorful prompt showing current working directory

🧰 Technologies Used
Tool / Library	Purpose
C++ (C++17)	Core programming language
Linux / WSL (Ubuntu)	Platform for development and testing
POSIX System Calls	Process creation, pipes, signals
Makefile	Build automation
G++ Compiler	Compilation
Terminal (Bash)	Interactive testing
⚙️ Installation & Setup
1️⃣ Clone this repository
git clone https://github.com/<your-username>/<your-repo-name>.git
cd <your-repo-name>

2️⃣ Build the project

Make sure you’re in a Linux or WSL environment:

make

3️⃣ Run the shell
./myshell

💡 Example Usage
/mnt/c/Users/...$ ls -la
/mnt/c/Users/...$ echo "Hello World" > out.txt
/mnt/c/Users/...$ cat out.txt
Hello World
/mnt/c/Users/...$ ls -la | grep cpp
/mnt/c/Users/...$ sleep 5 &
[1] 12345
/mnt/c/Users/...$ jobs
[1] (12345) Running   sleep 5 &
/mnt/c/Users/...$ fg %1

🧩 Project Structure
├── main.cpp         # Full implementation of the shell
├── Makefile         # Build configuration
├── README.md        # Project documentation
└── out.txt          # Example output file (optional)

🧪 Testing

Run different commands inside the shell:

ls | grep cpp
echo "Testing" > test.txt
cat < test.txt
sleep 10 &
jobs
fg %1

🧠 Key Learnings

Process creation using fork() and execvp()

Inter-process communication via pipe()

Signal handling (SIGINT, SIGTSTP, SIGCHLD)

Process groups and job control

File descriptor redirection using dup2()

🏁 Conclusion

This project successfully implements a custom command-line shell that demonstrates how modern shells manage processes, signals, and input/output streams.
It can be further extended with features like:

Command history

Autocompletion

Configuration file (.myshellrc)

👨‍💻 Author

Ayush Kumar Singh
📅 Date: November 2025
📧 Email: ayushkumarsingh866@gmail.com
🧩 Batch: 09
