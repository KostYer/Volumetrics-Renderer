#include "value_semantics_demo.h"

#include <iostream>
#include <memory>
#include <string>
#include <utility>

struct Vec2
{
    int x;
    int y;
};

struct CopyTracked
{
    const char* name;
    int value;

    CopyTracked(const char* object_name, int object_value)
        : name(object_name),
          value(object_value)
    {
        std::cout << "construct       " << name << " value " << value << '\n';
    }

    CopyTracked(const CopyTracked& other)
        : name("copy constructed"),
          value(other.value)
    {
        std::cout << "copy construct  from " << other.name << " value " << other.value << '\n';
    }

    CopyTracked& operator=(const CopyTracked& other)
    {
        std::cout << "copy assign     " << name << " receives value from " << other.name << '\n';

        if (this != &other)
        {
            value = other.value;
        }

        return *this;
    }

    ~CopyTracked()
    {
        std::cout << "destruct        " << name << " value " << value << '\n';
    }
};

struct ShallowView
{
    const char* name;
    int* value;
};

struct DeepOwnedValue
{
    const char* name;
    std::unique_ptr<int> value;

    DeepOwnedValue(const char* object_name, int object_value)
        : name(object_name),
          value(std::make_unique<int>(object_value))
    {
        std::cout << "construct deep value " << name << " at " << value.get() << '\n';
    }

    DeepOwnedValue(const DeepOwnedValue& other)
        : name("deep copy"),
          value(std::make_unique<int>(*other.value))
    {
        std::cout << "deep copy from " << other.name << " into new storage " << value.get() << '\n';
    }

    DeepOwnedValue& operator=(const DeepOwnedValue& other)
    {
        std::cout << "deep copy assign " << name << " from " << other.name << '\n';

        if (this != &other)
        {
            value = std::make_unique<int>(*other.value);
        }

        return *this;
    }
};

struct MovableBuffer
{
    const char* name;
    std::unique_ptr<int> value;

    MovableBuffer(const char* buffer_name, int buffer_value)
        : name(buffer_name),
          value(std::make_unique<int>(buffer_value))
    {
        std::cout << "construct buffer " << name << " owning " << value.get() << '\n';
    }

    MovableBuffer(const MovableBuffer& other)
        : name("copy constructed buffer"),
          value(std::make_unique<int>(*other.value))
    {
        std::cout << "copy buffer from " << other.name << " into new storage " << value.get() << '\n';
    }

    MovableBuffer& operator=(const MovableBuffer& other)
    {
        std::cout << "copy assign buffer " << name << " from " << other.name << '\n';

        if (this != &other)
        {
            value = std::make_unique<int>(*other.value);
        }

        return *this;
    }

    MovableBuffer(MovableBuffer&& other) noexcept
        : name("move constructed buffer"),
          value(std::move(other.value))
    {
        std::cout << "move buffer from " << other.name << " taking storage " << value.get() << '\n';
    }

    MovableBuffer& operator=(MovableBuffer&& other) noexcept
    {
        std::cout << "move assign buffer " << name << " from " << other.name << '\n';

        if (this != &other)
        {
            value = std::move(other.value);
        }

        return *this;
    }
};

struct ExclusiveTicket
{
    const char* name;
    std::unique_ptr<int> id;

    ExclusiveTicket(const char* ticket_name, int ticket_id)
        : name(ticket_name),
          id(std::make_unique<int>(ticket_id))
    {
        std::cout << "create ticket " << name << " id " << *id << '\n';
    }

    ExclusiveTicket(const ExclusiveTicket&) = delete;
    ExclusiveTicket& operator=(const ExclusiveTicket&) = delete;

    ExclusiveTicket(ExclusiveTicket&& other) noexcept
        : name(other.name),
          id(std::move(other.id))
    {
        std::cout << "move construct ticket " << name << '\n';
    }

    ExclusiveTicket& operator=(ExclusiveTicket&& other) noexcept
    {
        std::cout << "move assign ticket " << name << " from " << other.name << '\n';

        if (this != &other)
        {
            name = other.name;
            id = std::move(other.id);
        }

        return *this;
    }

    ~ExclusiveTicket()
    {
        if (id == nullptr)
        {
            std::cout << "destroy empty ticket " << name << '\n';
            return;
        }

        std::cout << "destroy ticket " << name << " id " << *id << '\n';
    }
};

struct RuleOfZeroProfile
{
    std::string name;
    std::unique_ptr<int> score;
};

struct RuleOfFiveBuffer
{
    const char* name;
    int* value;

    RuleOfFiveBuffer(const char* buffer_name, int buffer_value)
        : name(buffer_name),
          value(new int(buffer_value))
    {
        std::cout << "construct raw buffer " << name << " owning " << value << '\n';
    }

    ~RuleOfFiveBuffer()
    {
        std::cout << "destroy raw buffer " << name << " owning " << value << '\n';
        delete value;
    }

    RuleOfFiveBuffer(const RuleOfFiveBuffer& other)
        : name("copy constructed raw buffer"),
          value(new int(*other.value))
    {
        std::cout << "copy raw buffer from " << other.name << " into " << value << '\n';
    }

    RuleOfFiveBuffer& operator=(const RuleOfFiveBuffer& other)
    {
        std::cout << "copy assign raw buffer " << name << " from " << other.name << '\n';

        if (this != &other)
        {
            int* copied_value = new int(*other.value);
            delete value;
            value = copied_value;
        }

        return *this;
    }

    RuleOfFiveBuffer(RuleOfFiveBuffer&& other) noexcept
        : name(other.name),
          value(other.value)
    {
        other.value = nullptr;
        std::cout << "move raw buffer " << name << " taking " << value << '\n';
    }

    RuleOfFiveBuffer& operator=(RuleOfFiveBuffer&& other) noexcept
    {
        std::cout << "move assign raw buffer " << name << " from " << other.name << '\n';

        if (this != &other)
        {
            delete value;
            name = other.name;
            value = other.value;
            other.value = nullptr;
        }

        return *this;
    }
};

void print_vec2(const char* label, const Vec2& value)
{
    std::cout << label << ": (" << value.x << ", " << value.y << ")\n";
}

void move_copy(Vec2 position)
{
    position.x += 10;
    position.y += 20;
    print_vec2("inside move_copy", position);
}

void move_original(Vec2& position)
{
    position.x += 10;
    position.y += 20;
    print_vec2("inside move_original", position);
}

void run_value_copy_substep()
{
    std::cout << "\n5.1 Value semantics and independent copies\n";

    Vec2 player_position{3, 4};
    Vec2 saved_position = player_position;

    print_vec2("player position", player_position);
    print_vec2("saved position copy", saved_position);

    player_position.x = 100;

    print_vec2("player position after change", player_position);
    print_vec2("saved copy after original changed", saved_position);

    move_copy(player_position);
    print_vec2("player after pass by value", player_position);

    move_original(player_position);
    print_vec2("player after pass by reference", player_position);
}

void receive_by_value(CopyTracked value)
{
    std::cout << "inside receive_by_value with value " << value.value << '\n';
}

void run_copy_constructor_assignment_substep()
{
    std::cout << "\n5.2 Copy constructor and copy assignment\n";

    CopyTracked original{"original", 10};

    std::cout << "\nCreate a new object from an existing object\n";
    CopyTracked constructed_copy = original;

    std::cout << "\nReplace the value of an existing object\n";
    CopyTracked assigned_target{"assigned target", 99};
    assigned_target = original;

    std::cout << "\nPassing by value also copy-constructs the parameter\n";
    receive_by_value(original);

    std::cout << "\nAfter copying, objects are still independent\n";
    original.value = 42;
    std::cout << "original value: " << original.value << '\n';
    std::cout << "constructed copy value: " << constructed_copy.value << '\n';
    std::cout << "assigned target value: " << assigned_target.value << '\n';
}

void print_shallow_view(const ShallowView& view)
{
    std::cout << view.name << " sees value " << *view.value << " at " << view.value << '\n';
}

void print_deep_value(const DeepOwnedValue& object)
{
    std::cout << object.name << " owns value " << *object.value << " at " << object.value.get() << '\n';
}

void print_movable_buffer(const char* label, const MovableBuffer& buffer)
{
    if (buffer.value == nullptr)
    {
        std::cout << label << ": " << buffer.name << " is empty\n";
        return;
    }

    std::cout << label << ": " << buffer.name << " owns value " << *buffer.value << " at " << buffer.value.get() << '\n';
}

void print_ticket(const char* label, const ExclusiveTicket& ticket)
{
    if (ticket.id == nullptr)
    {
        std::cout << label << ": " << ticket.name << " is empty\n";
        return;
    }

    std::cout << label << ": " << ticket.name << " owns id " << *ticket.id << '\n';
}

void print_profile(const char* label, const RuleOfZeroProfile& profile)
{
    if (profile.score == nullptr)
    {
        std::cout << label << ": " << profile.name << " has no score\n";
        return;
    }

    std::cout << label << ": " << profile.name << " score " << *profile.score << '\n';
}

void print_rule_of_five_buffer(const char* label, const RuleOfFiveBuffer& buffer)
{
    if (buffer.value == nullptr)
    {
        std::cout << label << ": " << buffer.name << " is empty\n";
        return;
    }

    std::cout << label << ": " << buffer.name << " owns value " << *buffer.value << " at " << buffer.value << '\n';
}

void run_shallow_vs_deep_copy_substep()
{
    std::cout << "\n5.3 Shallow copy vs deep copy\n";

    std::cout << "\nShallow copy copies the address\n";
    int shared_number = 10;
    ShallowView first_view{"first view", &shared_number};
    ShallowView second_view = first_view;
    second_view.name = "second view";

    print_shallow_view(first_view);
    print_shallow_view(second_view);

    *second_view.value = 99;

    print_shallow_view(first_view);
    print_shallow_view(second_view);

    std::cout << "\nDeep copy creates separate owned storage\n";
    DeepOwnedValue first_owned{"first owned", 10};
    DeepOwnedValue second_owned = first_owned;

    print_deep_value(first_owned);
    print_deep_value(second_owned);

    *second_owned.value = 99;

    print_deep_value(first_owned);
    print_deep_value(second_owned);
}

void run_move_semantics_substep()
{
    std::cout << "\n5.4 Move semantics and std::move\n";

    MovableBuffer original{"original buffer", 10};

    std::cout << "\nCopying creates separate storage\n";
    MovableBuffer copied = original;
    print_movable_buffer("original after copy", original);
    print_movable_buffer("copied", copied);

    std::cout << "\nMoving transfers existing storage\n";
    MovableBuffer moved = std::move(original);
    print_movable_buffer("original after move", original);
    print_movable_buffer("moved", moved);

    std::cout << "\nMove assignment replaces the target's owned storage\n";
    MovableBuffer target{"target buffer", 99};
    target = std::move(moved);
    print_movable_buffer("moved after move assignment", moved);
    print_movable_buffer("target after move assignment", target);

    std::cout << "std::move only permits moving; the move constructor or assignment does the transfer\n";
}

void consume_ticket(ExclusiveTicket ticket)
{
    print_ticket("consume_ticket received", ticket);
    std::cout << "ticket will be destroyed when consume_ticket returns\n";
}

ExclusiveTicket create_ticket()
{
    ExclusiveTicket ticket{"factory ticket", 300};
    return ticket;
}

void run_move_only_types_substep()
{
    std::cout << "\n5.5 Move-only types\n";

    ExclusiveTicket ticket{"level access", 100};

    // This does not compile: ExclusiveTicket intentionally cannot be copied.
    // ExclusiveTicket copied = ticket;

    ExclusiveTicket moved_ticket = std::move(ticket);
    print_ticket("ticket after move", ticket);
    print_ticket("moved ticket", moved_ticket);

    // This does not compile either: passing by value would require a copy.
    // consume_ticket(moved_ticket);

    consume_ticket(std::move(moved_ticket));
    print_ticket("moved ticket after consume", moved_ticket);

    ExclusiveTicket returned_ticket = create_ticket();
    print_ticket("ticket returned from factory", returned_ticket);

    std::cout << "move-only types make single ownership visible in the type system\n";
}

void run_rule_of_zero_five_substep()
{
    std::cout << "\n5.6 Rule of Zero and Rule of Five\n";

    std::cout << "\nRule of Zero: compose from members that manage themselves\n";
    RuleOfZeroProfile profile{"Ada", std::make_unique<int>(42)};
    print_profile("profile", profile);

    RuleOfZeroProfile moved_profile = std::move(profile);
    print_profile("profile after move", profile);
    print_profile("moved profile", moved_profile);

    std::cout << "\nRule of Five: raw ownership forces explicit lifetime code\n";
    RuleOfFiveBuffer first{"first raw buffer", 10};
    RuleOfFiveBuffer copied = first;
    print_rule_of_five_buffer("first", first);
    print_rule_of_five_buffer("copied", copied);

    RuleOfFiveBuffer moved = std::move(first);
    print_rule_of_five_buffer("first after move", first);
    print_rule_of_five_buffer("moved", moved);

    RuleOfFiveBuffer assigned{"assigned raw buffer", 99};
    assigned = copied;
    print_rule_of_five_buffer("assigned after copy assignment", assigned);

    assigned = std::move(moved);
    print_rule_of_five_buffer("moved after move assignment", moved);
    print_rule_of_five_buffer("assigned after move assignment", assigned);

    std::cout << "prefer Rule of Zero; write the five only when the type directly owns a raw resource\n";
}

void run_value_semantics_demo()
{
    std::cout << "\nValue semantics, copy, and move demo\n";
    /*run_value_copy_substep();
    run_copy_constructor_assignment_substep();
    run_shallow_vs_deep_copy_substep();*/
    // run_move_semantics_substep();
    // run_move_only_types_substep();
    run_rule_of_zero_five_substep();
}
