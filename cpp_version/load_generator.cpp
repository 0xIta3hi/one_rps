#include <arpa/inet.h>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <netinet/in.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <vector>

// --- CONFIGURATION ---
constexpr int SERVER_PORT = 8080;
constexpr const char *SERVER_IP = "127.0.0.1";
constexpr int NUM_THREADS = 100;         // <--- How many concurrent connections you want
constexpr double RUN_TIME_SECONDS = 10.0; // <--- Benchmark duration
constexpr std::size_t PAYLOAD_SIZE = 4 * 1024;

// --- GLOBAL STATE ---
std::atomic<long> global_request_count{0};
std::atomic<bool> keep_running{true};

// Thread worker function
void thread_worker(int thread_id)
{
    int sock = 0;
    sockaddr_in serv_addr{};

    // 1. Create socket
    if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0)
    {
        std::printf("[Thread %d] Socket creation error\n", thread_id);
        return;
    }

    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(SERVER_PORT);
    inet_pton(AF_INET, SERVER_IP, &serv_addr.sin_addr);

    // 2. Connect to the server
    if (connect(sock, reinterpret_cast<sockaddr *>(&serv_addr), sizeof(serv_addr)) < 0)
    {
        std::printf("[Thread %d] Connection Failed!\n", thread_id);
        close(sock);
        return;
    }

    std::array<char, PAYLOAD_SIZE> request;
    std::array<char, PAYLOAD_SIZE> buffer;
    request.fill('A');

    // 3. Keep sending requests until the main thread tells everyone to stop
    while (keep_running.load())
    {
        if (send(sock, request.data(), request.size(), 0) < 0)
            break;
        if (recv(sock, buffer.data(), buffer.size(), 0) <= 0)
            break;

        // Atomically increment the total request counter (thread-safe)
        global_request_count.fetch_add(1);
    }

    close(sock);
}

int main()
{
    std::vector<std::thread> threads;
    threads.reserve(NUM_THREADS);

    std::printf("Connections: %d | Target Duration: %.1f seconds\n\n", NUM_THREADS, RUN_TIME_SECONDS);

    // 1. Record start time
    const auto start = std::chrono::steady_clock::now();

    // 2. Spawn the worker threads
    for (int i = 0; i < NUM_THREADS; i++)
    {
        threads.emplace_back(thread_worker, i + 1);
    }

    // 3. Main thread acts as the referee/timer
    while (true)
    {
        const auto current = std::chrono::steady_clock::now();
        double elapsed_seconds = std::chrono::duration<double>(current - start).count();

        if (elapsed_seconds >= RUN_TIME_SECONDS)
        {
            // Time's up! Signal threads to stop looping
            keep_running.store(false);

            // Wait for all worker threads to finish cleaning up and exit
            for (auto &t : threads)
            {
                t.join();
            }

            // Calculate metrics using the atomic total
            long long total_requests = global_request_count.load();
            double requests_per_second = static_cast<double>(total_requests) / elapsed_seconds;

            std::printf("--- Benchmark Complete ---\n");
            std::printf("Total Elapsed Time: %.4f seconds\n", elapsed_seconds);
            std::printf("Total Requests Sent: %lld\n", total_requests);
            std::printf("Throughput:         %.2f requests/sec\n", requests_per_second);
            break;
        }

        // Sleep for a fraction of a second so the main thread doesn't hog the CPU checking the time
    }

    return 0;
}
