# Linux System Administration and Process Management Toolkit

**Operating Systems Lab Major Project**  
**Student:** Abdul Haseeb  
**Student ID:** 17009  
**Section:** L

## Project overview

A menu-driven C++ application for Ubuntu Linux that demonstrates system information, process monitoring, file and directory operations, process creation with `fork()`, program execution with `exec()`, process synchronization with `wait()` and `waitpid()`, file permissions, and additional process/file-management features.

## Project files

- `main.cpp` - main menu and project modules.
- `student_worker.cpp` - separate program used by the Student File Processing System integration challenge.
- `build.sh` - compiles both C++ programs.
- `OS_Project_Report.pdf` - project report with explanation and screenshot evidence.
- `Project_Presentation.pptx` - project presentation.
- `OS Project All Screenshots/` - screenshots arranged by feature.
- `application_flow.png` and `integration_flow.png` - project flow diagrams.

## Requirements

- Ubuntu/Linux environment
- `g++` compiler
- Standard Linux utilities used by the project

## Build and run

Open a terminal in this project folder and run:

```bash
bash build.sh
./toolkit
```

The build script creates the `toolkit` and `student_worker` executables. Start the application from this project folder so its file operations use the project directory.
