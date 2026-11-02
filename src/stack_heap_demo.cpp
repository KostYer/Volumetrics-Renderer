#include "stack_heap_demo.h"

#include <iostream>
#include <memory>

struct TrackedObject
{
    const char* name;

    explicit TrackedObject(const char* object_name)
        : name(object_name)
    {
        std::cout << "construct " << name << '\n';
    }

    ~TrackedObject()
    {
        std::cout << "destruct  " << name << '\n';
    }

    void use() const
    {
        std::cout << "use       " << name << '\n';
    }
};

void run_inner_function()
{
    std::cout << "enter function\n";
    TrackedObject function_local{"function local"};
    std::cout << "leave function\n";
}

void run_nested_scope()
{
    std::cout << "enter outer scope\n";
    TrackedObject outer{"outer"};

    std::cout << "enter nested scope\n";
    {
        TrackedObject inner{"inner"};
        std::cout << "inside nested scope\n";
    }

    std::cout << "nested scope has ended\n";
    std::cout << "leave outer scope\n";
}

void run_automatic_storage_substep()
{
    std::cout << "\n3.1 Automatic storage\n";

    std::cout << "\nA local object lives until its function returns\n";
    run_inner_function();
    std::cout << "function has returned\n";

    std::cout << "\nA nested scope can make an object die earlier\n";
    run_nested_scope();
    std::cout << "outer scope has ended\n";
}

TrackedObject* create_dynamic_object()
{
    std::cout << "enter factory function\n";
    TrackedObject* object = new TrackedObject{"dynamic object"};
    object->use();
    std::cout << "leave factory function\n";
    return object;
}

void run_dynamic_storage_substep()
{
    std::cout << "\n3.2 Dynamic storage\n";

    TrackedObject* object = create_dynamic_object();

    std::cout << "factory function has returned\n";
    object->use();

    delete object;
    object = nullptr;

    std::cout << "dynamic object was explicitly deleted\n";
}

void process_with_manual_cleanup(bool fail_after_allocation)
{
    std::cout << "enter manual cleanup function\n";

    TrackedObject* object = new TrackedObject{"manually cleaned object"};

    if (fail_after_allocation)
    {
        std::cout << "early return path must remember delete\n";
        delete object;
        return;
    }

    object->use();

    std::cout << "normal path must also remember delete\n";
    delete object;
}

void demonstrate_leak_shape()
{
    std::cout << "leak shape example: allocate, then lose cleanup path\n";

    TrackedObject* object = new TrackedObject{"leaked object example"};
    object->use();

    std::cout << "if this function returned now without delete, the object would leak\n";
    delete object;
}

void run_manual_cleanup_substep()
{
    std::cout << "\n3.3 Manual cleanup is fragile\n";

    process_with_manual_cleanup(false);
    process_with_manual_cleanup(true);
    demonstrate_leak_shape();

    std::cout << "manual cleanup means every exit path must be correct\n";
}

void process_with_raii_cleanup(bool fail_after_allocation)
{
    std::cout << "enter RAII cleanup function\n";

    std::unique_ptr<TrackedObject> object = std::make_unique<TrackedObject>("RAII-owned object");

    if (fail_after_allocation)
    {
        std::cout << "early return path does not write delete\n";
        return;
    }

    object->use();

    std::cout << "normal path also does not write delete\n";
}

void run_raii_heap_ownership_substep()
{
    std::cout << "\n3.4 Heap ownership with RAII\n";

    process_with_raii_cleanup(false);
    process_with_raii_cleanup(true);

    std::cout << "unique_ptr is a local object; its destructor deletes the heap object\n";
}

struct LocalCounter
{
    int value;

    void increment()
    {
        ++value;
    }
};

struct Job
{
    TrackedObject tracker;
    int priority;

    explicit Job(int job_priority)
        : tracker("job owned by caller"),
          priority(job_priority)
    {
    }

    void run() const
    {
        std::cout << "run job with priority " << priority << '\n';
    }
};

std::unique_ptr<Job> create_job(int priority)
{
    return std::make_unique<Job>(priority);
}

struct Operation
{
    virtual ~Operation() = default;
    virtual int apply(int value) const = 0;
};

struct AddOperation : Operation
{
    int apply(int value) const override
    {
        return value + 10;
    }
};

struct MultiplyOperation : Operation
{
    int apply(int value) const override
    {
        return value * 10;
    }
};

std::unique_ptr<Operation> choose_operation(bool multiply)
{
    if (multiply)
    {
        return std::make_unique<MultiplyOperation>();
    }

    return std::make_unique<AddOperation>();
}

void observe_job(const Job* job)
{
    if (job == nullptr)
    {
        std::cout << "no job to observe\n";
        return;
    }

    std::cout << "observed job priority " << job->priority << '\n';
}

void run_choosing_stack_vs_heap_substep()
{
    std::cout << "\n3.5 Choosing stack vs heap\n";

    std::cout << "\nPrefer automatic storage for simple local work\n";
    LocalCounter counter{0};
    counter.increment();
    std::cout << "counter value: " << counter.value << '\n';

    std::cout << "\nUse dynamic storage when ownership must leave the creating function\n";
    std::unique_ptr<Job> job = create_job(5);
    job->run();

    std::cout << "\nUse dynamic storage for runtime polymorphism through a base type\n";
    std::unique_ptr<Operation> operation = choose_operation(true);
    std::cout << "operation result: " << operation->apply(3) << '\n';

    std::cout << "\nBorrow with a raw pointer when you need observation, not ownership\n";
    const Job* observed_job = job.get();
    observe_job(observed_job);

    job.reset();
    observed_job = nullptr;
    observe_job(observed_job);

    std::cout << "heap is not the default; use it when the lifetime or type shape needs it\n";
}

void run_stack_heap_demo()
{
    std::cout << "\nStack vs heap demo\n";
    run_automatic_storage_substep();
    run_dynamic_storage_substep();
    run_manual_cleanup_substep();
    run_raii_heap_ownership_substep();
    run_choosing_stack_vs_heap_substep();
}
