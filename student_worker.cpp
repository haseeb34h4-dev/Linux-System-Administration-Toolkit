// Separate program executed by main.cpp through execl() in the integration challenge.
// Build: g++ -std=c++17 -Wall -Wextra -pedantic student_worker.cpp -o student_worker

#include <iostream>
#include <string>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

using namespace std;

int main(int argc, char *argv[]) {
    cout << "Hello from the separate student_worker program!" << endl;
    cout << "This program was started by exec() inside the child process." << endl;

    if (argc != 2) {
        cerr << "Usage: ./student_worker StudentRecords/student.txt" << endl;
        return 1;
    }

    if (string(argv[1]) != "StudentRecords/student.txt") {
        cerr << "This worker only processes the project's StudentRecords/student.txt file." << endl;
        return 1;
    }

    int fd = open(argv[1], O_RDONLY | O_NOFOLLOW);
    if (fd == -1) {
        cerr << "Could not open student record: " << strerror(errno) << endl;
        return 1;
    }

    cout << "Reading the student record through the Linux read() system call:" << endl;
    char buffer[256];
    while (true) {
        ssize_t count = read(fd, buffer, sizeof(buffer));
        if (count == 0) break;
        if (count < 0) {
            if (errno == EINTR) continue;
            cerr << "Read failed: " << strerror(errno) << endl;
            close(fd);
            return 1;
        }
        cout.write(buffer, count);
    }

    close(fd);
    cout << "student_worker completed successfully." << endl;
    return 0;
}
