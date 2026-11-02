#include "smart_pointers_demo.h"

#include <iostream>
#include <memory>

struct OwnedResource
{
    const char* name;
    int use_count;

    explicit OwnedResource(const char* resource_name)
        : name(resource_name),
          use_count(0)
    {
        std::cout << "acquire resource: " << name << '\n';
    }

    OwnedResource(const OwnedResource&) = delete;
    OwnedResource& operator=(const OwnedResource&) = delete;

    ~OwnedResource()
    {
        std::cout << "release resource: " << name << '\n';
    }

    void use() const
    {
        std::cout << "use resource: " << name << '\n';
    }

    void mark_used()
    {
        ++use_count;
        std::cout << "mark resource used: " << name << " (" << use_count << ")\n";
    }
};

std::unique_ptr<OwnedResource> create_resource(const char* name)
{
    return std::make_unique<OwnedResource>(name);
}

void borrow_resource(const OwnedResource& resource)
{
    resource.use();
    std::cout << "borrow_resource does not take ownership\n";
}

void take_resource(std::unique_ptr<OwnedResource> resource)
{
    resource->use();
    std::cout << "take_resource owns the resource until the function returns\n";
}

void run_unique_ptr_ownership_substep()
{
    std::cout << "\n4.1 unique_ptr: exclusive ownership\n";

    std::unique_ptr<OwnedResource> first_owner = create_resource("first");
    borrow_resource(*first_owner);

    // This does not compile because unique_ptr cannot be copied.
    // std::unique_ptr<OwnedResource> illegal_copy = first_owner;

    std::unique_ptr<OwnedResource> second_owner = std::move(first_owner);

    if (first_owner == nullptr)
    {
        std::cout << "first_owner is empty after move\n";
    }

    second_owner->use();
    second_owner.reset();
    std::cout << "reset destroyed the resource owned by second_owner\n";

    take_resource(create_resource("temporary"));
    std::cout << "temporary resource was destroyed when take_resource returned\n";
}

void inspect_without_ownership(const OwnedResource& resource)
{
    resource.use();
    std::cout << "inspect_without_ownership cannot destroy or keep the resource\n";
}

void mutate_without_ownership(OwnedResource& resource)
{
    resource.mark_used();
    std::cout << "mutate_without_ownership changes the resource but does not own it\n";
}

void consume_with_ownership(std::unique_ptr<OwnedResource> resource)
{
    resource->mark_used();
    std::cout << "consume_with_ownership received ownership\n";
}

void run_unique_ptr_parameter_substep()
{
    std::cout << "\n4.2 Passing unique_ptr: borrow vs transfer\n";

    std::unique_ptr<OwnedResource> resource = create_resource("parameter-demo");

    inspect_without_ownership(*resource);
    mutate_without_ownership(*resource);

    if (resource != nullptr)
    {
        std::cout << "caller still owns resource after borrow calls\n";
    }

    // This does not compile: passing by value would require copying unique_ptr.
    // consume_with_ownership(resource);

    consume_with_ownership(std::move(resource));

    if (resource == nullptr)
    {
        std::cout << "caller no longer owns resource after transfer\n";
    }
}

struct CacheEntry
{
    std::shared_ptr<OwnedResource> resource;
};

struct ActiveJob
{
    std::shared_ptr<OwnedResource> resource;
};

void print_shared_owner_count(const char* label, const std::shared_ptr<OwnedResource>& resource)
{
    std::cout << label << ": " << resource.use_count() << " shared owners\n";
}

ActiveJob start_job_from_cache(const CacheEntry& cache_entry)
{
    ActiveJob job{cache_entry.resource};
    std::cout << "job shares ownership with cache\n";
    print_shared_owner_count("owners inside start_job_from_cache", cache_entry.resource);
    return job;
}

void run_shared_ptr_ownership_substep()
{
    std::cout << "\n4.3 shared_ptr: shared ownership\n";

    CacheEntry cache{std::make_shared<OwnedResource>("shared-resource")};
    print_shared_owner_count("after cache load", cache.resource);

    {
        ActiveJob job = start_job_from_cache(cache);
        print_shared_owner_count("while cache and job both exist", cache.resource);

        cache.resource.reset();
        std::cout << "cache released its shared_ptr\n";

        job.resource->use();
        print_shared_owner_count("job still owns resource", job.resource);
    }

    std::cout << "job scope ended; last shared owner released\n";
}

struct ResourceObserver
{
    std::weak_ptr<OwnedResource> watched_resource;

    void draw_preview() const
    {
        const std::shared_ptr<OwnedResource> resource = watched_resource.lock();

        if (resource == nullptr)
        {
            std::cout << "observer: resource is gone\n";
            return;
        }

        resource->use();
        std::cout << "observer: resource was alive only for this preview call\n";
    }
};

void run_weak_ptr_observer_substep()
{
    std::cout << "\n4.4 weak_ptr: observe without owning\n";

    ResourceObserver observer;

    {
        std::shared_ptr<OwnedResource> owner = std::make_shared<OwnedResource>("observed-resource");
        observer.watched_resource = owner;

        std::cout << "owner count before preview: " << owner.use_count() << '\n';
        observer.draw_preview();
        std::cout << "owner count after preview: " << owner.use_count() << '\n';

        std::cout << "owner scope is about to end\n";
    }

    observer.draw_preview();
}

void draw_without_owning(const OwnedResource& resource)
{
    resource.use();
    std::cout << "draw only borrows; it should not receive a smart pointer\n";
}

void install_level_resource(std::unique_ptr<OwnedResource> resource)
{
    resource->use();
    std::cout << "level system took exclusive ownership\n";
}

void run_choosing_ownership_model_substep()
{
    std::cout << "\n4.5 Choosing the right ownership model\n";

    std::cout << "\nBorrow when a function only needs temporary access\n";
    std::unique_ptr<OwnedResource> local_owner = create_resource("local-owner");
    draw_without_owning(*local_owner);

    std::cout << "\nTransfer unique ownership when exactly one system should own cleanup\n";
    install_level_resource(std::move(local_owner));

    if (local_owner == nullptr)
    {
        std::cout << "caller cannot keep using ownership after transfer\n";
    }

    std::cout << "\nUse shared_ptr only when multiple owners really must keep it alive\n";
    std::shared_ptr<OwnedResource> cache_owner = std::make_shared<OwnedResource>("shared-menu-resource");
    std::shared_ptr<OwnedResource> open_screen_owner = cache_owner;
    std::cout << "owners after opening screen: " << cache_owner.use_count() << '\n';

    cache_owner.reset();
    open_screen_owner->use();
    std::cout << "screen kept resource alive after cache released it\n";

    std::cout << "\nUse weak_ptr when a system should observe without extending lifetime\n";
    ResourceObserver observer{open_screen_owner};
    open_screen_owner.reset();
    observer.draw_preview();

    std::cout << "ownership type should describe the lifetime contract\n";
}

void run_smart_pointers_demo()
{
    std::cout << "\nSmart pointers demo\n";
    /*run_unique_ptr_ownership_substep();
    run_unique_ptr_parameter_substep();
    run_shared_ptr_ownership_substep();*/
    // run_weak_ptr_observer_substep();
    run_choosing_ownership_model_substep();
}
