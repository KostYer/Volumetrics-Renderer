#include "concurrency_demo.h"

#include <iostream>
#include <memory>
#include <thread>

namespace
{
struct RenderJob
{
    int job_id;
    int tile_count;
};

void process_job_by_value(RenderJob job)
{
    std::cout << "value worker copied job " << job.job_id
              << " with " << job.tile_count << " tiles\n";
}

void process_job_by_reference(const RenderJob& job)
{
    std::cout << "reference worker reads job " << job.job_id
              << " with " << job.tile_count << " tiles\n";
}

void process_job_by_shared_owner(std::shared_ptr<const RenderJob> job)
{
    std::cout << "shared-owner worker keeps job " << job->job_id
              << " alive with " << job->tile_count << " tiles\n";
}

void run_borrowed_reference_joined()
{
    RenderJob local_job{20, 4};
    std::thread worker([&local_job]() {
        process_job_by_reference(local_job);
    });

    worker.join();
    std::cout << "borrowed reference was safe because join happened before local_job died\n";
}
}

void run_concurrency_demo()
{
    std::cout << "\nBasic concurrency demo\n";
    std::cout << "\n14.3/14.3 Lifetime and ownership issues across threads\n";

    RenderJob stack_job{10, 3};
    std::thread value_worker(process_job_by_value, stack_job);

    stack_job.tile_count = 99;
    std::cout << "main thread changed original stack_job tile count to "
              << stack_job.tile_count << '\n';

    value_worker.join();

    run_borrowed_reference_joined();

    auto shared_job = std::make_shared<RenderJob>(RenderJob{30, 6});
    std::thread shared_worker(process_job_by_shared_owner, shared_job);

    shared_job.reset();
    std::cout << "main thread released its shared_ptr copy\n";

    shared_worker.join();

    // Bad pattern: do not detach a thread that captured a reference to a local object.
    // void launch_bad_detached_worker()
    // {
    //     RenderJob local_job{40, 8};
    //
    //     std::thread([&local_job]() {
    //         process_job_by_reference(local_job);
    //     }).detach();
    // }
    //
    // local_job is destroyed when launch_bad_detached_worker returns.
    // The detached thread could later read a dangling reference.

    std::cout << "copy data into a thread when it needs its own independent input\n";
    std::cout << "borrow by reference only when the referenced object outlives the worker\n";
    std::cout << "use shared ownership when the worker must keep an object alive\n";
}
