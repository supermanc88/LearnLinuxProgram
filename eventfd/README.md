# EventFD with UDS Example

This example demonstrates advanced Linux IPC (Inter-Process Communication) techniques using `eventfd` and Unix Domain Sockets (UDS) with file descriptor passing.

## What This Example Demonstrates

### 1. **EventFD**
- A Linux-specific mechanism for event notification
- Creates a file descriptor that can be used for event signaling
- Allows processes to wait for events using standard I/O operations (read/write)
- More efficient than pipes for simple event notification

### 2. **Unix Domain Socket (UDS)**
- Creates a socketpair for local inter-process communication
- Uses `AF_UNIX` domain for communication between related processes

### 3. **File Descriptor Passing (SCM_RIGHTS)**
- Demonstrates passing file descriptors between processes via UDS
- Uses `sendmsg()` and `recvmsg()` with ancillary data (`SCM_RIGHTS`)
- Allows sharing of kernel resources (like eventfd) across process boundaries

## How It Works

```
┌──────────────┐                           ┌──────────────┐
│    Parent    │                           │    Child     │
└──────┬───────┘                           └──────┬───────┘
       │                                          │
       │ 1. Create eventfd                        │
       │ 2. Create socketpair                     │
       │ 3. Fork                                  │
       ├──────────────────────────────────────────┤
       │                                          │
       │ 4. Send eventfd via UDS (SCM_RIGHTS)     │
       │ ─────────────────────────────────────────>
       │                                          │
       │                          5. Receive eventfd
       │                          6. Do some work  │
       │                          7. Write to eventfd
       │ <─────────────────────────────────────────
       │                                          │
       │ 8. Read from eventfd (get notification)  │
       │                                          │
       │                          9. Write again   │
       │ <─────────────────────────────────────────
       │                                          │
       │ 10. Read notification                    │
       │ 11. Wait for child exit                  │
       │                                          │
```

## Building and Running

### Build with CMake:
```bash
mkdir -p build
cd build
cmake ..
make
```

### Run the example:
```bash
./build/eventfd_uds_example
```

### Expected Output:
```
=== eventfd with UDS File Descriptor Transfer Example ===

Created Unix Domain Socket pair: [3, 4]
Created eventfd: 5

[Parent] Process started (PID: 12345)
[Parent] Sending eventfd to child...
[Parent] eventfd sent successfully
[Parent] Waiting for events from child...
[Child] Process started (PID: 12346)
[Child] Waiting to receive eventfd...
[Child] Received eventfd: 5
[Child] Performing some work...
[Child] Signaling parent via eventfd (writing value: 1)...
[Child] Signal sent successfully
[Parent] Event received! Counter value: 1 (event #1)
[Child] Sending another signal (value: 5)...
[Parent] Event received! Counter value: 5 (event #2)
[Child] Process exiting
[Parent] Waiting for child to exit...
[Parent] Child exited with status: 0
[Parent] Process exiting

=== Example completed ===
```

## Key Concepts

### EventFD Creation
```c
int eventfd = eventfd(0, EFD_CLOEXEC);
```
- Initial counter value: 0
- `EFD_CLOEXEC`: Close the fd on exec()

### Sending File Descriptor
```c
int send_fd(int socket, int fd_to_send)
```
- Uses `sendmsg()` with `SCM_RIGHTS` ancillary data
- Transfers the file descriptor to another process

### Receiving File Descriptor
```c
int recv_fd(int socket)
```
- Uses `recvmsg()` to receive the file descriptor
- Extracts fd from ancillary data

### EventFD Signaling
```c
uint64_t value = 1;
write(eventfd, &value, sizeof(value));  // Signal
```

### EventFD Waiting
```c
uint64_t counter;
read(eventfd, &counter, sizeof(counter));  // Wait and read
```

## Use Cases

1. **Process Synchronization**: Notify parent when child completes a task
2. **Event Aggregation**: Multiple threads/processes can write, one reader gets sum
3. **Resource Sharing**: Share event notification mechanism across processes
4. **Service Handoff**: Pass event handlers to other processes (like in systemd)

## Platform Requirements

- **Linux**: This example uses Linux-specific features (`eventfd`, `SCM_RIGHTS`)
- **Kernel**: eventfd requires Linux kernel 2.6.22 or later
- **Compiler**: GCC or Clang with C11 support

## Further Reading

- `man 2 eventfd` - eventfd system call
- `man 2 sendmsg` - sending messages on sockets
- `man 7 unix` - Unix domain sockets
- `man 3 cmsg` - Control message macros (SCM_RIGHTS)

