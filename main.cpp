// Linux System Administration and Process Management Toolkit
// Operating Systems Lab Major Project - Individual Submission


#include <iostream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>
#include <limits>
#include <ctime>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>

#include <dirent.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

using namespace std;

// ---------- Common input and output helpers ----------

string readLine(const string &prompt) {
    cout << prompt;
    string value;
    getline(cin, value);
    return value;
}

int readNumber(const string &prompt, int minimum, int maximum) {
    while (true) {
        string line = readLine(prompt);
        istringstream input(line);
        int value;
        string extra;

        if ((input >> value) && !(input >> extra) && value >= minimum && value <= maximum) {
            return value;
        }

        cout << "Invalid input. Enter a number from " << minimum
             << " to " << maximum << ".\n";
    }
}

bool isSafeName(const string &name) {
    if (name.empty() || name == "." || name == ".." || name.size() > 100) {
        return false;
    }

    // User-entered paths are kept to one filename/directory name.
    // This prevents absolute paths, parent-directory paths, and shell characters.
    for (unsigned char ch : name) {
        if (!(isalnum(ch) || ch == '.' || ch == '_' || ch == '-')) {
            return false;
        }
    }
    return true;
}

string readSafeName(const string &prompt) {
    while (true) {
        string name = readLine(prompt);
        if (isSafeName(name)) {
            return name;
        }
        cout << "Invalid name. Use letters, numbers, dot, underscore or hyphen only. "
             << "Do not enter folders or a full path.\n";
    }
}

bool writeAll(int fd, const char *data, size_t length) {
    size_t written = 0;
    while (written < length) {
        ssize_t result = write(fd, data + written, length - written);
        if (result < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        written += static_cast<size_t>(result);
    }
    return true;
}

string currentTimeText() {
    time_t now = time(nullptr);
    tm localTime{};
    localtime_r(&now, &localTime);
    char buffer[40];
    strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &localTime);
    return buffer;
}

void logOperation(const string &message) {
    int fd = open("operations.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd == -1) {
        cerr << "Warning: could not open operations.log: " << strerror(errno) << '\n';
        return;
    }

    string line = "[" + currentTimeText() + "] " + message + "\n";
    if (!writeAll(fd, line.c_str(), line.size())) {
        cerr << "Warning: could not write to operations.log: " << strerror(errno) << '\n';
    }
    close(fd);
}

void printHeading(const string &heading) {
    cout << "\n============================================================\n";
    cout << "  " << heading << "\n";
    cout << "============================================================\n";
}

bool pathExists(const string &path) {
    struct stat info{};
    return lstat(path.c_str(), &info) == 0;
}

bool ensureDirectory(const string &path) {
    if (mkdir(path.c_str(), 0755) == 0) return true;
    if (errno == EEXIST) {
        struct stat info{};
        // lstat() rejects a symbolic link to a directory outside the project.
        if (lstat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode)) return true;
    }
    cerr << "Could not create directory " << path << ": " << strerror(errno) << '\n';
    return false;
}

void printPermissionBits(mode_t mode) {
    cout << "Owner:  "
         << ((mode & S_IRUSR) ? "Read " : "- ")
         << ((mode & S_IWUSR) ? "Write " : "- ")
         << ((mode & S_IXUSR) ? "Execute" : "-") << '\n';
    cout << "Group:  "
         << ((mode & S_IRGRP) ? "Read " : "- ")
         << ((mode & S_IWGRP) ? "Write " : "- ")
         << ((mode & S_IXGRP) ? "Execute" : "-") << '\n';
    cout << "Others: "
         << ((mode & S_IROTH) ? "Read " : "- ")
         << ((mode & S_IWOTH) ? "Write " : "- ")
         << ((mode & S_IXOTH) ? "Execute" : "-") << '\n';
}

void printNumericPermissions(mode_t mode) {
    cout << setfill('0') << setw(3) << oct << (mode & 0777) << dec << setfill(' ');
}

bool readFileCopy(const string &source, const string &destination, bool overwrite) {
    if (source == destination) {
        cout << "Source and destination are the same file.\n";
        return false;
    }

    int input = open(source.c_str(), O_RDONLY | O_NOFOLLOW);
    if (input == -1) {
        cout << "Cannot open source file: " << strerror(errno) << '\n';
        return false;
    }

    struct stat sourceInfo{};
    if (fstat(input, &sourceInfo) == -1 || !S_ISREG(sourceInfo.st_mode)) {
        cout << "The source must be a regular file.\n";
        close(input);
        return false;
    }

    int flags = O_WRONLY | O_CREAT | O_NOFOLLOW | (overwrite ? O_TRUNC : O_EXCL);
    int output = open(destination.c_str(), flags, sourceInfo.st_mode & 0777);
    if (output == -1) {
        cout << "Cannot create destination file: " << strerror(errno) << '\n';
        close(input);
        return false;
    }

    char buffer[4096];
    bool success = true;
    while (true) {
        ssize_t count = read(input, buffer, sizeof(buffer));
        if (count == 0) break;
        if (count < 0) {
            if (errno == EINTR) continue;
            success = false;
            break;
        }
        if (!writeAll(output, buffer, static_cast<size_t>(count))) {
            success = false;
            break;
        }
    }

    close(input);
    if (close(output) == -1) success = false;

    if (!success) {
        int savedError = errno;
        unlink(destination.c_str());
        cout << "Copy failed: " << strerror(savedError) << '\n';
        return false;
    }
    return true;
}

void showChildStatus(pid_t child, int status) {
    cout << "Child PID: " << child << '\n';
    if (WIFEXITED(status)) {
        int code = WEXITSTATUS(status);
        cout << "Child exited normally. Exit status: " << code << '\n';
        cout << (code == 0 ? "Result: Success\n" : "Result: Non-zero status (failure/other result)\n");
    } else if (WIFSIGNALED(status)) {
        cout << "Child was terminated by signal " << WTERMSIG(status) << ".\n";
    } else {
        cout << "Child ended with an unhandled process state.\n";
    }
}

// ---------- Module 1: System Information and Monitoring ----------

void systemInformation() {
    printHeading("SYSTEM INFORMATION AND MONITORING");

    cout << "Username:\n";
    system("whoami");

    cout << "\nOperating System:\n";
    system("uname -s");

    cout << "\nCurrent Date and Time:\n";
    system("date");

    cout << "\nCPU Information:\n";
    system("lscpu | grep -E 'Architecture|CPU(s):|Model name' | head -n 6");

    cout << "\nMemory Usage:\n";
    system("free -h");

    cout << "\nDisk Usage (project working directory):\n";
    system("df -h .");

    cout << "\nSystem Uptime:\n";
    system("uptime -p");

    cout << "\nSystem information displayed successfully.\n";
    logOperation("Displayed system information and resource usage");
}

// ---------- Module 2: Process Monitoring and Management ----------

void listProcesses() {
    printHeading("RUNNING PROCESSES");
    system("ps -eo pid,ppid,stat,comm --sort=pid");
    logOperation("Displayed running processes");
}

void searchProcess() {
    printHeading("SEARCH FOR A PROCESS");
    string name = readSafeName("Enter exact process name (example: bash): ");
    string command = "pgrep -a -x '" + name + "'"; // name is restricted to safe characters
    FILE *pipe = popen(command.c_str(), "r");
    if (pipe == nullptr) {
        cout << "Could not run process search.\n";
        logOperation("Process search could not be started");
        return;
    }

    char line[512];
    bool found = false;
    cout << "\nSearch results:\n";
    while (fgets(line, sizeof(line), pipe) != nullptr) {
        cout << line;
        found = true;
    }
    int result = pclose(pipe);

    if (found) {
        cout << "Process found. The number at the beginning of each line is its PID.\n";
    } else {
        cout << "No process with the exact name '" << name << "' was found.\n";
    }
    (void)result;
    logOperation("Searched for process: " + name);
}

void terminateProcess() {
    printHeading("TERMINATE A PROCESS");
    int entered = readNumber("Enter process ID (PID): ", 2, 2147483647);
    pid_t pid = static_cast<pid_t>(entered);

    if (pid == getpid()) {
        cout << "The toolkit cannot terminate itself.\n";
        logOperation("Blocked an attempt to terminate the toolkit itself");
        return;
    }

    if (kill(pid, 0) == -1) {
        if (errno == ESRCH) cout << "This process does not exist.\n";
        else if (errno == EPERM) cout << "Permission denied for this process.\n";
        else cout << "Could not check process: " << strerror(errno) << '\n';
        logOperation("Could not verify process PID " + to_string(pid));
        return;
    }

    string answer = readLine("Are you sure you want to send SIGTERM to this process? (y/n): ");
    if (answer != "y" && answer != "Y") {
        cout << "Termination cancelled.\n";
        logOperation("Cancelled termination of PID " + to_string(pid));
        return;
    }

    if (kill(pid, SIGTERM) == 0) {
        cout << "SIGTERM sent successfully to PID " << pid << ".\n";
        cout << "The process may take a moment to terminate.\n";
        logOperation("Sent SIGTERM to PID " + to_string(pid));
    } else {
        cout << "Could not terminate process: " << strerror(errno) << '\n';
        logOperation("Failed to terminate PID " + to_string(pid));
    }
}

void processManagementMenu() {
    while (true) {
        printHeading("PROCESS MONITORING AND MANAGEMENT");
        cout << "1. Display running processes\n";
        cout << "2. Search for a process by name\n";
        cout << "3. Terminate a process by PID\n";
        cout << "0. Return to main menu\n";
        int choice = readNumber("Enter your choice: ", 0, 3);
        if (choice == 0) return;
        if (choice == 1) listProcesses();
        else if (choice == 2) searchProcess();
        else terminateProcess();
    }
}

// ---------- Module 3: File and Directory Management ----------

void createFile() {
    printHeading("CREATE FILE");
    string name = readSafeName("Enter new file name: ");
    int fd = open(name.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0644);
    if (fd == -1) {
        cout << "File was not created: " << strerror(errno) << '\n';
        logOperation("Failed to create file: " + name);
        return;
    }
    close(fd);
    cout << "File created successfully: " << name << '\n';
    logOperation("Created file: " + name);
}

void createDirectory() {
    printHeading("CREATE DIRECTORY");
    string name = readSafeName("Enter new directory name: ");
    if (mkdir(name.c_str(), 0755) == 0) {
        cout << "Directory created successfully: " << name << '\n';
        logOperation("Created directory: " + name);
    } else {
        cout << "Directory was not created: " << strerror(errno) << '\n';
        logOperation("Failed to create directory: " + name);
    }
}

void listDirectory() {
    printHeading("PROJECT DIRECTORY CONTENTS");
    DIR *directory = opendir(".");
    if (directory == nullptr) {
        cout << "Could not open working directory: " << strerror(errno) << '\n';
        return;
    }
    dirent *entry;
    while ((entry = readdir(directory)) != nullptr) {
        if (string(entry->d_name) == "." || string(entry->d_name) == "..") continue;
        struct stat info{};
        if (lstat(entry->d_name, &info) == 0) {
            cout << (S_ISDIR(info.st_mode) ? "[DIR]  " : "[FILE] ")
                 << entry->d_name << '\n';
        }
    }
    closedir(directory);
    logOperation("Listed project directory contents");
}

void copyFileMenu() {
    printHeading("COPY FILE");
    string source = readSafeName("Enter source file name: ");
    string destination = readSafeName("Enter destination file name: ");
    if (readFileCopy(source, destination, false)) {
        cout << "File copied successfully.\n";
        logOperation("Copied file " + source + " to " + destination);
    } else {
        logOperation("File copy failed: " + source + " to " + destination);
    }
}

void renameFileMenu() {
    printHeading("RENAME OR MOVE FILE (WITHIN PROJECT DIRECTORY)");
    string oldName = readSafeName("Enter current file name: ");
    string newName = readSafeName("Enter new file name: ");
    if (pathExists(newName)) {
        cout << "Destination already exists. Choose another name.\n";
        logOperation("Rename cancelled because destination exists: " + newName);
        return;
    }
    if (rename(oldName.c_str(), newName.c_str()) == 0) {
        cout << "File renamed successfully.\n";
        logOperation("Renamed " + oldName + " to " + newName);
    } else {
        cout << "Rename failed: " << strerror(errno) << '\n';
        logOperation("Rename failed: " + oldName + " to " + newName);
    }
}

void deleteFileMenu() {
    printHeading("DELETE FILE");
    string name = readSafeName("Enter file name to delete: ");
    struct stat info{};
    if (lstat(name.c_str(), &info) == -1) {
        cout << "File does not exist.\n";
        logOperation("Delete request failed because file does not exist: " + name);
        return;
    }
    if (!S_ISREG(info.st_mode)) {
        cout << "For safety, this option deletes regular files only.\n";
        logOperation("Delete request rejected for a non-regular file: " + name);
        return;
    }
    string answer = readLine("Permanently delete this file? (y/n): ");
    if (answer != "y" && answer != "Y") {
        cout << "Delete cancelled.\n";
        logOperation("Cancelled deletion of file: " + name);
        return;
    }
    if (unlink(name.c_str()) == 0) {
        cout << "File deleted successfully.\n";
        logOperation("Deleted file: " + name);
    } else {
        cout << "Delete failed: " << strerror(errno) << '\n';
        logOperation("Failed to delete file: " + name);
    }
}

void fileInformation() {
    printHeading("FILE INFORMATION");
    string name = readSafeName("Enter file name: ");
    struct stat info{};
    if (lstat(name.c_str(), &info) == -1) {
        cout << "Could not read file information: " << strerror(errno) << '\n';
        logOperation("Could not read file information: " + name);
        return;
    }
    cout << "Name: " << name << '\n';
    cout << "Size: " << info.st_size << " bytes\n";
    cout << "Inode: " << info.st_ino << '\n';
    cout << "Permissions: ";
    printNumericPermissions(info.st_mode);
    cout << "\nType: " << (S_ISDIR(info.st_mode) ? "Directory" :
                        S_ISREG(info.st_mode) ? "Regular file" : "Other") << '\n';
    logOperation("Displayed file information: " + name);
}

void fileManagementMenu() {
    while (true) {
        printHeading("FILE AND DIRECTORY MANAGEMENT");
        cout << "1. Create file\n";
        cout << "2. Create directory\n";
        cout << "3. Copy file\n";
        cout << "4. Rename file\n";
        cout << "5. Delete file\n";
        cout << "6. List project directory contents\n";
        cout << "7. Display file information\n";
        cout << "0. Return to main menu\n";
        int choice = readNumber("Enter your choice: ", 0, 7);
        if (choice == 0) return;
        if (choice == 1) createFile();
        else if (choice == 2) createDirectory();
        else if (choice == 3) copyFileMenu();
        else if (choice == 4) renameFileMenu();
        else if (choice == 5) deleteFileMenu();
        else if (choice == 6) listDirectory();
        else fileInformation();
    }
}

// ---------- Module 4: Process Creation Using fork() ----------

void createTwoChildren() {
    printHeading("PROCESS CREATION USING fork()");
    cout << "Original parent PID: " << getpid() << '\n';
    cout << "Creating two child processes...\n";
    cout.flush();

    vector<pid_t> children;
    for (int i = 1; i <= 2; ++i) {
        cout.flush();
        pid_t child = fork();
        if (child < 0) {
            perror("fork failed");
            break;
        }
        if (child == 0) {
            cout << "Child " << i << " PID: " << getpid()
                 << ", Parent PID: " << getppid() << '\n';
            if (i == 1) {
                cout << "Child 1 task: calculating the sum from 1 to 5 = 15.\n";
            } else {
                cout << "Child 2 task: displaying even numbers: 2 4 6 8.\n";
            }
            cout << "Child " << i << ": task completed.\n";
            cout.flush();
            exit(0);
        }
        children.push_back(child);
        cout << "Parent created Child " << i << " with PID " << child << '\n';
    }

    for (pid_t child : children) {
        int status = 0;
        if (waitpid(child, &status, 0) == -1) perror("waitpid failed");
        else showChildStatus(child, status);
    }
    cout << "Parent: all created child processes have completed.\n";
    logOperation("Created and synchronized two child processes using fork()");
}

// ---------- Module 5: Process Execution Using exec() ----------

void executeDateProgram() {
    printHeading("PROCESS EXECUTION USING execlp()");
    cout << "Parent PID: " << getpid() << '\n';
    cout << "The child will now execute the Linux date program.\n";
    cout << "The message after execlp() is only reached if execution fails.\n";
    cout.flush();

    pid_t child = fork();
    if (child < 0) {
        perror("fork failed");
        return;
    }

    if (child == 0) {
        cout << "Child PID " << getpid() << ": before exec() call.\n";
        cout << "Executing date...\n";
        cout.flush();
        execlp("date", "date", static_cast<char *>(nullptr));
        perror("execlp failed");
        _exit(127); // This line is reached only when execlp fails.
    }

    int status = 0;
    if (waitpid(child, &status, 0) == -1) {
        perror("waitpid failed");
    } else {
        cout << "Parent: executed program finished.\n";
        showChildStatus(child, status);
    }
    logOperation("Executed date program in a child process using execlp()");
}

// ---------- Module 6: Process Termination and Synchronization ----------

void exitAndWaitDemo() {
    printHeading("exit(), wait() AND waitpid() DEMONSTRATION");

    // First child demonstrates exit(0) and the wait() system call.
    cout.flush();
    pid_t first = fork();
    if (first < 0) {
        perror("fork failed");
        return;
    }
    if (first == 0) {
        cout << "Child 1 PID " << getpid() << ": finishing successfully with exit(0).\n";
        cout.flush();
        exit(0);
    }

    int firstStatus = 0;
    pid_t finished = wait(&firstStatus);
    if (finished == -1) perror("wait failed");
    else {
        cout << "Parent used wait() and collected child PID " << finished << ".\n";
        showChildStatus(finished, firstStatus);
    }

    // Second child demonstrates exit(1) and waitpid().
    cout.flush();
    pid_t second = fork();
    if (second < 0) {
        perror("fork failed");
        return;
    }
    if (second == 0) {
        cout << "Child 2 PID " << getpid() << ": finishing with exit(1).\n";
        cout.flush();
        exit(1);
    }

    int secondStatus = 0;
    if (waitpid(second, &secondStatus, 0) == -1) perror("waitpid failed");
    else {
        cout << "Parent used waitpid() to collect the second child.\n";
        showChildStatus(second, secondStatus);
    }
    logOperation("Demonstrated exit(0), exit(1), wait() and waitpid()");
}

void orphanProcessDemo() {
    printHeading("ORPHAN PROCESS DEMONSTRATION");
    cout << "The intermediate parent will end while its child is still running.\n";
    cout.flush();

    pid_t intermediate = fork();
    if (intermediate < 0) {
        perror("fork failed");
        return;
    }

    if (intermediate == 0) {
        pid_t orphan = fork();
        if (orphan < 0) {
            perror("fork for orphan failed");
            _exit(1);
        }
        if (orphan > 0) {
            cout << "Intermediate parent PID " << getpid()
                 << " is ending now. Its child PID is " << orphan << ".\n";
            cout.flush();
            exit(0);
        }

        cout << "Child PID " << getpid() << " initially has PPID " << getppid() << ".\n";
        cout << "Child will keep running for 3 seconds after its parent ends.\n";
        cout.flush();
        sleep(3);
        cout << "Child PID " << getpid() << " now has PPID " << getppid()
             << " (adopted by a system process).\n";
        cout.flush();
        _exit(0);
    }

    int status = 0;
    if (waitpid(intermediate, &status, 0) == -1) perror("waitpid failed");
    cout << "The intermediate parent has ended. Waiting briefly for the orphan demonstration to finish...\n";
    sleep(4);
    cout << "Orphan demonstration completed. The adopting process may be PID 1 or another system process.\n";
    logOperation("Demonstrated an orphan process using a short-lived intermediate parent");
}

void zombieProcessDemo() {
    printHeading("ZOMBIE PROCESS DEMONSTRATION");
    cout.flush();
    pid_t child = fork();
    if (child < 0) {
        perror("fork failed");
        return;
    }

    if (child == 0) {
        cout << "Child PID " << getpid() << " is exiting now with exit(0).\n";
        cout.flush();
        exit(0);
    }

    cout << "Parent PID: " << getpid() << '\n';
    cout << "Child PID: " << child << '\n';
    cout << "The parent will not call wait() immediately, so the child becomes a zombie.\n";
    cout << "The program will display the process state with ps before reaping the child.\n";
    cout.flush();

    sleep(2); // Give the child time to exit before checking its state.
    string inspectCommand = "ps -o pid,ppid,stat,cmd -p " + to_string(child);
    cout << "\nProcess table entry while the child is not yet collected:\n";
    cout.flush();
    system(inspectCommand.c_str());
    cout << "\nThe Z in the STAT column means the child is a zombie.\n";
    cout << "Waiting briefly, then the parent will call waitpid() to reap it.\n";
    cout.flush();
    sleep(4);
    int status = 0;
    if (waitpid(child, &status, 0) == -1) perror("waitpid failed");
    else {
        cout << "Parent used waitpid() and reaped child " << child << ".\n";
        cout << "The zombie entry has now been removed.\n";
    }
    logOperation("Demonstrated a zombie process and then reaped it using waitpid()");
}

void processSynchronizationMenu() {
    while (true) {
        printHeading("PROCESS TERMINATION AND SYNCHRONIZATION");
        cout << "1. Demonstrate exit(0), exit(1), wait() and waitpid()\n";
        cout << "2. Demonstrate an orphan process\n";
        cout << "3. Demonstrate a zombie process (automatic ps check)\n";
        cout << "0. Return to main menu\n";
        int choice = readNumber("Enter your choice: ", 0, 3);
        if (choice == 0) return;
        if (choice == 1) exitAndWaitDemo();
        else if (choice == 2) orphanProcessDemo();
        else zombieProcessDemo();
    }
}

// ---------- Module 7: File Permissions Management ----------

void displayPermissions(const string &name) {
    struct stat info{};
    if (lstat(name.c_str(), &info) == -1 || S_ISLNK(info.st_mode)) {
        cout << "Could not read permissions, or the path is a symbolic link.\n";
        logOperation("Could not read permissions: " + name);
        return;
    }
    cout << "Current Permissions: ";
    printNumericPermissions(info.st_mode);
    cout << '\n';
}

void changeFilePermissions() {
    printHeading("FILE PERMISSIONS MANAGEMENT");
    string name = readSafeName("Enter file name: ");
    struct stat info{};
    if (lstat(name.c_str(), &info) == -1 || !S_ISREG(info.st_mode)) {
        cout << "File does not exist, is not a regular file, or cannot be accessed.\n";
        return;
    }
    displayPermissions(name);
    string modeText = readLine("Enter new permission (755, 644 or 700): ");
    if (modeText.size() != 3 || modeText.find_first_not_of("01234567") != string::npos) {
        cout << "Invalid permission. Enter exactly three octal digits, such as 755, 644 or 700.\n";
        logOperation("Invalid permission value entered for " + name);
        return;
    }
    mode_t mode = static_cast<mode_t>((modeText[0] - '0') * 64 +
                                     (modeText[1] - '0') * 8 +
                                     (modeText[2] - '0'));
    if (chmod(name.c_str(), mode) == 0) {
        cout << "Permissions updated successfully.\nNew Permissions: ";
        struct stat updatedInfo{};
        if (lstat(name.c_str(), &updatedInfo) == 0) {
            printNumericPermissions(updatedInfo.st_mode);
            cout << '\n';
        } else {
            cout << "Could not read the updated permissions.\n";
        }
        logOperation("Changed permissions of " + name + " to " + modeText);
    } else {
        cout << "Permission change failed: " << strerror(errno) << '\n';
        logOperation("Failed to change permissions of " + name);
    }
}

void permissionMenu() {
    while (true) {
        printHeading("FILE PERMISSIONS MANAGEMENT");
        cout << "1. Display current permissions\n";
        cout << "2. Change permissions (755, 644, 700, etc.)\n";
        cout << "3. Explain read, write and execute permissions\n";
        cout << "0. Return to main menu\n";
        int choice = readNumber("Enter your choice: ", 0, 3);
        if (choice == 0) return;
        if (choice == 1) {
            string name = readSafeName("Enter file name: ");
            displayPermissions(name);
            logOperation("Displayed permissions of " + name);
        } else if (choice == 2) {
            changeFilePermissions();
        } else {
            cout << "Read (r = 4): view file contents.\n";
            cout << "Write (w = 2): change or edit file contents.\n";
            cout << "Execute (x = 1): run a program file.\n";
            cout << "The three octal digits represent Owner, Group and Others.\n";
            cout << "Example 755 = owner rwx, group r-x, others r-x.\n";
            cout << "Example 644 = owner rw-, group r--, others r--.\n";
            cout << "Example 700 = owner rwx, group ---, others ---.\n";
            logOperation("Displayed file permission explanation");
        }
    }
}

// ---------- Advanced Features ----------

void viewExecutionLog() {
    printHeading("EXECUTION LOG");
    logOperation("Viewed execution log");
    int fd = open("operations.log", O_RDONLY);
    if (fd == -1) {
        cout << "No execution log is available yet.\n";
        return;
    }
    char buffer[1024];
    ssize_t count;
    while ((count = read(fd, buffer, sizeof(buffer))) > 0) {
        cout.write(buffer, count);
    }
    if (count < 0) cout << "Error reading log: " << strerror(errno) << '\n';
    close(fd);
}

void permissionAnalyzer() {
    printHeading("PERMISSION ANALYZER");
    string name = readSafeName("Enter file name: ");
    struct stat info{};
    if (lstat(name.c_str(), &info) == -1 || S_ISLNK(info.st_mode)) {
        cout << "Cannot analyze the file or the path is a symbolic link.\n";
        logOperation("Permission analysis failed for " + name);
        return;
    }
    cout << "File: " << name << "\nPermissions: ";
    printNumericPermissions(info.st_mode);
    cout << "\n\nPermission details:\n";
    printPermissionBits(info.st_mode);
    logOperation("Analyzed owner, group and others permissions for " + name);
}

void automaticBackup() {
    printHeading("AUTOMATIC BACKUP");
    string name = readSafeName("Enter the file name to back up: ");
    if (!ensureDirectory("backups")) return;
    string destination = "backups/" + name + ".bak";
    if (readFileCopy(name, destination, true)) {
        cout << "Backup created: " << destination << '\n';
        logOperation("Created backup of " + name + " at " + destination);
    } else {
        logOperation("Backup failed for " + name);
    }
}

void multipleChildManagement() {
    printHeading("MULTIPLE CHILD MANAGEMENT USING waitpid()");
    const int exitCodes[3] = {0, 1, 2};
    vector<pid_t> children;

    for (int i = 0; i < 3; ++i) {
        cout.flush();
        pid_t child = fork();
        if (child < 0) {
            perror("fork failed");
            break;
        }
        if (child == 0) {
            cout << "Child " << (i + 1) << " PID " << getpid()
                 << " will exit with code " << exitCodes[i] << ".\n";
            cout.flush();
            exit(exitCodes[i]);
        }
        children.push_back(child);
    }

    for (pid_t child : children) {
        int status = 0;
        if (waitpid(child, &status, 0) == -1) perror("waitpid failed");
        else showChildStatus(child, status);
    }
    cout << "Parent collected the status of each child using waitpid().\n";
    logOperation("Created three children and collected different exit codes with waitpid()");
}

// ---------- Integration Challenge: Student File Processing System ----------

void studentFileProcessingSystem() {
    printHeading("STUDENT FILE PROCESSING SYSTEM - INTEGRATION CHALLENGE");
    cout << "This option runs all required integration steps in one sequence.\n\n";

    if (!ensureDirectory("StudentRecords")) {
        logOperation("Integration challenge stopped: could not create StudentRecords");
        return;
    }
    cout << "Step 1: StudentRecords directory is ready.\n";

    string studentName;
    do {
        studentName = readLine("Enter student name for student.txt: ");
        if (studentName.empty()) cout << "Student name cannot be empty.\n";
    } while (studentName.empty());
    string rollNumber;
    do {
        rollNumber = readLine("Enter roll number: ");
        if (rollNumber.empty()) cout << "Roll number cannot be empty.\n";
    } while (rollNumber.empty());
    string contents = "Student Name: " + studentName + "\nRoll Number: " + rollNumber +
                      "\nProject: Linux System Administration Toolkit\n";

    int fd = open("StudentRecords/student.txt", O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0644);
    if (fd == -1) {
        cout << "Could not create student.txt: " << strerror(errno) << '\n';
        logOperation("Integration challenge stopped: student.txt could not be created");
        return;
    }
    bool writeOk = writeAll(fd, contents.c_str(), contents.size());
    if (fchmod(fd, 0644) == -1) writeOk = false;
    if (close(fd) == -1) writeOk = false;
    if (!writeOk) {
        cout << "Could not write student record or set permission.\n";
        logOperation("Integration challenge failed while preparing student.txt");
        return;
    }
    cout << "Step 2: StudentRecords/student.txt created.\n";
    cout << "Step 3: File permission set to 644.\nCurrent permission: ";
    displayPermissions("StudentRecords/student.txt");

    cout << "Step 4: Creating a child process using fork().\n";
    cout << "Step 5: The child will execute the separate student_worker program.\n";
    cout.flush();

    pid_t child = fork();
    if (child < 0) {
        perror("fork failed");
        logOperation("Integration challenge failed at fork()");
        return;
    }

    if (child == 0) {
        execl("./student_worker", "student_worker", "StudentRecords/student.txt",
              static_cast<char *>(nullptr));
        perror("execl student_worker failed");
        _exit(127);
    }

    cout << "Parent PID: " << getpid() << ", Child PID: " << child << '\n';
    cout << "Step 6: Parent is waiting for the child using waitpid().\n";
    int status = 0;
    bool waited = (waitpid(child, &status, 0) != -1);
    if (!waited) {
        perror("waitpid failed");
    } else {
        cout << "Step 7: Final process status:\n";
        showChildStatus(child, status);
    }

    cout << "Step 8: Creating a backup of the student file.\n";
    if (!ensureDirectory("backups")) {
        logOperation("Integration challenge: backup directory unavailable");
        return;
    }
    if (readFileCopy("StudentRecords/student.txt", "backups/student_backup.txt", true)) {
        cout << "Backup created: backups/student_backup.txt\n";
    } else {
        cout << "Backup could not be created.\n";
    }

    if (waited && WIFEXITED(status) && WEXITSTATUS(status) == 0) {
        cout << "Integration Challenge completed successfully.\n";
        logOperation("Completed Student File Processing integration challenge");
    } else {
        cout << "Integration sequence finished, but the worker program reported a problem.\n";
        cout << "Check that student_worker was compiled using the build instructions.\n";
        logOperation("Integration challenge completed with worker error");
    }
}

void advancedFeaturesMenu() {
    while (true) {
        printHeading("ADVANCED FEATURES");
        cout << "1. View execution log (date and time)\n";
        cout << "2. Permission analyzer (owner, group and others)\n";
        cout << "3. Automatic backup of a selected file\n";
        cout << "4. Multiple child management (three exit codes)\n";
        cout << "5. Student File Processing System (Integration Challenge)\n";
        cout << "0. Return to main menu\n";
        int choice = readNumber("Enter your choice: ", 0, 5);
        if (choice == 0) return;
        if (choice == 1) viewExecutionLog();
        else if (choice == 2) permissionAnalyzer();
        else if (choice == 3) automaticBackup();
        else if (choice == 4) multipleChildManagement();
        else studentFileProcessingSystem();
    }
}

// ---------- Main application ----------

void showMainMenu() {
    printHeading("LINUX SYSTEM ADMINISTRATION AND PROCESS MANAGEMENT TOOLKIT");
    cout << "1. System Information and Monitoring\n";
    cout << "2. Process Monitoring and Management\n";
    cout << "3. File and Directory Management\n";
    cout << "4. Process Creation (fork)\n";
    cout << "5. Process Execution (exec)\n";
    cout << "6. Process Termination and Synchronization\n";
    cout << "7. File Permissions Management\n";
    cout << "8. Advanced Features\n";
    cout << "9. Exit\n";
}

int main() {
    char workingDirectory[1024];
    if (getcwd(workingDirectory, sizeof(workingDirectory)) != nullptr) {
        cout << "Project working directory: " << workingDirectory << '\n';
    }
    cout << "File operations accept names only and remain inside this working directory.\n";
    cout << "Start the program from the OS_Major_Project folder.\n";
    logOperation("Toolkit started");

    while (true) {
        showMainMenu();
        int choice = readNumber("Enter your choice: ", 1, 9);

        if (choice == 1) systemInformation();
        else if (choice == 2) processManagementMenu();
        else if (choice == 3) fileManagementMenu();
        else if (choice == 4) createTwoChildren();
        else if (choice == 5) executeDateProgram();
        else if (choice == 6) processSynchronizationMenu();
        else if (choice == 7) permissionMenu();
        else if (choice == 8) advancedFeaturesMenu();
        else {
            cout << "Thank you for using the Linux System Administration Toolkit.\n";
            logOperation("Toolkit exited normally");
            break;
        }
    }
    return 0;
}
