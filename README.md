# FOS Operating System Project

A team Operating Systems course project (2025) that extends **FOS**, an educational x86 operating system written in C, running on the Bochs emulator.

## What We Worked On
- **Memory management:** dynamic allocator, kernel heap and user heap
- **Fault handling:** page placement and replacement (Optimal, Clock, LRU aging, Modified Clock)
- **Shared memory:** creating and accessing shared objects
- **CPU scheduling:** priority-based Round Robin with starvation handling
- **Kernel protection:** channels, sleep locks and kernel semaphores

## Tech Stack
C, x86 Assembly, GNU Make, Bochs

## How to Run
Requires the course's FOS toolchain (i386 cross-compiler and Bochs) on Windows.

1. Clone the repository:
   ```bash
   git clone https://github.com/ahmed3ssam0/OS_Project-FOS.git
   ```
2. Place `FOS_PROJECT_2025_TEMPLATE` where the toolchain expects it and run `FOS_Developer_Console.bat`.
3. In the console that opens, build and start the OS:
   ```bash
   make
   bochscon.bat
   ```
