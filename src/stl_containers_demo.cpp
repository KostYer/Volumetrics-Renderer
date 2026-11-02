#include "stl_containers_demo.h"

#include <iostream>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

struct Sample
{
    int value;
};

struct TrackedElement
{
    int id;

    explicit TrackedElement(int element_id)
        : id(element_id)
    {
        std::cout << "construct element " << id << '\n';
    }

    TrackedElement(const TrackedElement& other)
        : id(other.id)
    {
        std::cout << "copy construct element " << id << '\n';
    }

    TrackedElement(TrackedElement&& other) noexcept
        : id(other.id)
    {
        std::cout << "move construct element " << id << '\n';
        other.id = -1;
    }

    TrackedElement& operator=(const TrackedElement& other)
    {
        std::cout << "copy assign element " << id << " from " << other.id << '\n';
        id = other.id;
        return *this;
    }

    TrackedElement& operator=(TrackedElement&& other) noexcept
    {
        std::cout << "move assign element " << id << " from " << other.id << '\n';
        id = other.id;
        other.id = -1;
        return *this;
    }

    ~TrackedElement()
    {
        std::cout << "destruct element " << id << '\n';
    }
};

void print_samples(const char* label, const std::vector<Sample>& samples)
{
    std::cout << label << " size " << samples.size() << ", capacity " << samples.capacity() << '\n';

    for (std::size_t index = 0; index < samples.size(); ++index)
    {
        std::cout << "  [" << index << "] value " << samples[index].value
                  << " at " << &samples[index] << '\n';
    }
}

void run_vector_basics_substep()
{
    std::cout << "\n7.1 vector basics and contiguous storage\n";

    std::vector<Sample> samples;
    samples.reserve(4);

    std::cout << "after reserve size " << samples.size()
              << ", capacity " << samples.capacity() << '\n';

    samples.push_back(Sample{10});
    samples.push_back(Sample{20});
    samples.push_back(Sample{30});

    print_samples("after push_back", samples);

    samples[1].value = 99;
    print_samples("after indexed mutation", samples);

    const Sample* first_address = samples.data();
    std::cout << "data() points to first element at " << first_address << '\n';

    samples.push_back(Sample{40});
    print_samples("after filling reserved capacity", samples);

    std::cout << "vector owns its elements and destroys them when the vector dies\n";
}

void run_vector_lifetime_substep()
{
    std::cout << "\n7.2 Vector ownership and element lifetime\n";

    {
        std::vector<TrackedElement> elements;
        elements.reserve(3);

        std::cout << "reserved storage; no TrackedElement objects are alive yet\n";

        elements.emplace_back(1);
        elements.emplace_back(2);
        elements.emplace_back(3);

        std::cout << "after emplace_back size " << elements.size()
                  << ", capacity " << elements.capacity() << '\n';

        std::cout << "pop_back destroys the last live element\n";
        elements.pop_back();

        std::cout << "after pop_back size " << elements.size()
                  << ", capacity " << elements.capacity() << '\n';

        std::cout << "clear destroys all remaining live elements but keeps capacity\n";
        elements.clear();

        std::cout << "after clear size " << elements.size()
                  << ", capacity " << elements.capacity() << '\n';

        elements.emplace_back(4);
        std::cout << "leaving vector scope with one live element\n";
    }

    std::cout << "vector object is gone; its storage has been released\n";
}

void run_vector_invalidation_substep()
{
    std::cout << "\n7.3 Iterator, pointer, and reference invalidation\n";

    std::vector<Sample> samples;
    samples.reserve(2);
    samples.push_back(Sample{10});
    samples.push_back(Sample{20});

    print_samples("before reallocation", samples);

    Sample* saved_pointer = &samples[0];
    std::vector<Sample>::iterator saved_iterator = samples.begin();
    const std::size_t saved_index = 0;

    std::cout << "saved pointer before reallocation: " << saved_pointer << '\n';
    std::cout << "saved iterator points to address: " << &*saved_iterator << '\n';

    samples.push_back(Sample{30});

    print_samples("after push_back beyond capacity", samples);
    std::cout << "old saved pointer value: " << saved_pointer << '\n';
    std::cout << "do not dereference the old pointer or iterator after reallocation\n";
    std::cout << "safe access by saved index: " << samples[saved_index].value << '\n';

    Sample* fresh_pointer = &samples[0];
    std::vector<Sample>::iterator fresh_iterator = samples.begin();
    std::cout << "fresh pointer after reallocation: " << fresh_pointer << '\n';
    std::cout << "fresh iterator address after reallocation: " << &*fresh_iterator << '\n';

    std::cout << "\nErase invalidates erased elements and elements after them\n";
    samples.erase(samples.begin());
    print_samples("after erasing first element", samples);

    std::cout << "saved index 0 now refers to a different element: " << samples[0].value << '\n';
    std::cout << "reacquire pointers, references, and iterators after mutating vector structure\n";
}

void print_sample_values(const char* label, const std::vector<Sample>& samples)
{
    std::cout << label << ':';

    for (const Sample& sample : samples)
    {
        std::cout << ' ' << sample.value;
    }

    std::cout << '\n';
}

void run_iterators_ranges_substep()
{
    std::cout << "\n7.4 Iterators and range-based loops\n";

    std::vector<Sample> samples{
        Sample{1},
        Sample{2},
        Sample{3},
    };

    print_sample_values("initial", samples);

    std::cout << "iterator loop mutates elements through the iterator\n";
    for (std::vector<Sample>::iterator iterator = samples.begin(); iterator != samples.end(); ++iterator)
    {
        iterator->value *= 10;
    }
    print_sample_values("after iterator loop", samples);

    std::cout << "range loop by value changes only local copies\n";
    for (Sample sample : samples)
    {
        sample.value += 1;
    }
    print_sample_values("after range by value", samples);

    std::cout << "range loop by mutable reference changes vector elements\n";
    for (Sample& sample : samples)
    {
        sample.value += 1;
    }
    print_sample_values("after range by mutable reference", samples);

    std::cout << "range loop by const reference reads without copying or mutating\n";
    int total = 0;
    for (const Sample& sample : samples)
    {
        total += sample.value;
    }
    std::cout << "total: " << total << '\n';

    std::cout << "do not change vector structure while iterating unless the loop is designed for it\n";
}

void print_ordered_scores(const std::map<std::string, int>& scores)
{
    std::cout << "ordered map iteration:";

    for (const auto& [name, score] : scores)
    {
        std::cout << ' ' << name << '=' << score;
    }

    std::cout << '\n';
}

void print_unordered_scores(const std::unordered_map<std::string, int>& scores)
{
    std::cout << "unordered map iteration:";

    for (const auto& [name, score] : scores)
    {
        std::cout << ' ' << name << '=' << score;
    }

    std::cout << '\n';
}

void run_maps_substep()
{
    std::cout << "\n7.5 Maps and unordered maps\n";

    std::map<std::string, int> ordered_scores;
    ordered_scores.emplace("zara", 30);
    ordered_scores.emplace("alex", 10);
    ordered_scores["mira"] = 20;
    ordered_scores["alex"] = 15;

    print_ordered_scores(ordered_scores);

    const std::string requested_name = "mira";
    const auto ordered_iterator = ordered_scores.find(requested_name);
    if (ordered_iterator != ordered_scores.end())
    {
        std::cout << "found ordered score for " << requested_name << ": "
                  << ordered_iterator->second << '\n';
    }

    if (!ordered_scores.contains("noah"))
    {
        std::cout << "ordered map has no score for noah\n";
    }

    std::unordered_map<std::string, int> hashed_scores;
    hashed_scores.emplace("zara", 30);
    hashed_scores.emplace("alex", 10);
    hashed_scores["mira"] = 20;
    hashed_scores["alex"] = 15;

    print_unordered_scores(hashed_scores);

    std::cout << "map keeps keys sorted; unordered_map optimizes lookup by hash and does not promise sorted iteration\n";
}

void run_choosing_container_substep()
{
    std::cout << "\n7.6 Choosing the right container\n";

    std::cout << "\nUse vector for ordered dense sequences\n";
    std::vector<std::string> draw_commands{
        "clear",
        "draw background",
        "draw player",
    };
    
    std::string* ptr0 = &draw_commands[0];
    std::string* ptr1 = &draw_commands[1];
    std::cout << "pointer 0 address before" << ptr0 << '\n'; // Address of the 0th element
    std::cout << "pointer 1 address before" << ptr1 << '\n'; // Address of the 0th element
    
    
    
    std::cout << "se vector for ordered dense << '=' <<  sequence";
 
    draw_commands.push_back("present");

    for (std::size_t index = 0; index < draw_commands.size(); ++index)
    {
        std::cout << "command " << index << ": " << draw_commands[index] << '\n';
    }
    
    std::cout << "pointer 0 address after" << ptr0 << '\n'; // Address of the 0th element
    std::cout << "pointer 1 address after" << ptr1 << '\n'; // Address of the 0th element

    std::cout << "\nUse unordered_map for direct lookup when sorted order is not needed\n";
    std::unordered_map<std::string, int> resource_slots{
        {"player", 0},
        {"background", 1},
        {"font", 2},
    };

    const auto resource_iterator = resource_slots.find("font");
    if (resource_iterator != resource_slots.end())
    {
        std::cout << "font slot: " << resource_iterator->second << '\n';
    }

    std::cout << "\nUse map when ordered key iteration matters\n";
    std::map<std::string, int> sorted_settings{
        {"height", 720},
        {"width", 1280},
        {"samples", 4},
    };

    for (const auto& [name, value] : sorted_settings)
    {
        std::cout << name << '=' << value << '\n';
    }

    std::cout << "container choice should match access pattern, ordering needs, and invalidation tolerance\n";
}

void run_stl_containers_demo()
{
    std::cout << "\nSTL containers demo\n";
    // run_vector_basics_substep();
    // run_vector_lifetime_substep();
    // run_vector_invalidation_substep();
    // run_iterators_ranges_substep();
    // run_maps_substep();
    run_choosing_container_substep();
}
