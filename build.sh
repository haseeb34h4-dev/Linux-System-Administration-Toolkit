#!/bin/bash
# Build both C++ programs for the Operating Systems Lab Major Project.
set -e

g++ -std=c++17 -Wall -Wextra -pedantic main.cpp -o toolkit
g++ -std=c++17 -Wall -Wextra -pedantic student_worker.cpp -o student_worker

echo "Build completed successfully."
echo "Run the application with: ./toolkit"
