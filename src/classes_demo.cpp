#include "classes_demo.h"

#include <algorithm>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class Counter
{
public:
    Counter(const char* counter_name, int initial_value)
        : name_(counter_name),
          value_(initial_value)
    {
        std::cout << "construct counter " << name_ << " with value " << value_ << '\n';
    }

    void increment()
    {
        ++value_;
    }

    void add(int amount)
    {
        value_ += amount;
    }

    int value() const
    {
        return value_;
    }

    void print() const
    {
        std::cout << name_ << " value " << value_ << '\n';
    }

private:
    const char* name_;
    int value_;
};

class TrackedMember
{
public:
    explicit TrackedMember(const char* member_name)
        : name_(member_name)
    {
        std::cout << "construct member " << name_ << '\n';
    }

    ~TrackedMember()
    {
        std::cout << "destruct member " << name_ << '\n';
    }

private:
    const char* name_;
};

class ScopedOperation
{
public:
    explicit ScopedOperation(const char* operation_name)
        : name_(operation_name),
          input_("input"),
          output_("output")
    {
        std::cout << "construct operation " << name_ << '\n';
    }

    ~ScopedOperation()
    {
        std::cout << "destruct operation " << name_ << '\n';
    }

    void run() const
    {
        std::cout << "run operation " << name_ << '\n';
    }

private:
    const char* name_;
    TrackedMember input_;
    TrackedMember output_;
};

class Health
{
public:
    explicit Health(int maximum)
        : current_(maximum),
          maximum_(maximum)
    {
        if (maximum_ < 1)
        {
            maximum_ = 1;
            current_ = 1;
        }
    }

    void damage(int amount)
    {
        if (amount < 0)
        {
            return;
        }

        current_ = std::max(0, current_ - amount);
    }

    void heal(int amount)
    {
        if (amount < 0)
        {
            return;
        }

        current_ = std::min(maximum_, current_ + amount);
    }

    int current() const
    {
        return current_;
    }

    int maximum() const
    {
        return maximum_;
    }

    bool is_alive() const
    {
        return current_ > 0;
    }

    void print(const char* label) const
    {
        std::cout << label << ": " << current_ << "/" << maximum_
                  << ", alive " << is_alive() << '\n';
    }

private:
    int current_;
    int maximum_;
};

struct PlainPoint
{
    int x;
    int y;
};

class ExplicitPublicPoint
{
public:
    int x;
    int y;
};

class DefaultPrivatePoint
{
    int x;
    int y;

public:
    DefaultPrivatePoint(int initial_x, int initial_y)
        : x(initial_x),
          y(initial_y)
    {
    }

    void print(const char* label) const
    {
        std::cout << label << ": (" << x << ", " << y << ")\n";
    }
};

class DrawCommand
{
public:
    virtual ~DrawCommand()
    {
        std::cout << "destroy DrawCommand base part\n";
    }

    virtual void execute() const = 0;
    virtual int estimated_pixels() const = 0;
};

class ClearCommand final : public DrawCommand
{
public:
    explicit ClearCommand(const char* color)
        : color_(color)
    {
    }

    ~ClearCommand() override
    {
        std::cout << "destroy ClearCommand for " << color_ << '\n';
    }

    void execute() const override
    {
        std::cout << "clear render target to " << color_ << '\n';
    }

    int estimated_pixels() const override
    {
        return 800 * 600;
    }

private:
    const char* color_;
};

class SpriteCommand final : public DrawCommand
{
public:
    SpriteCommand(const char* texture_name, int width, int height)
        : texture_name_(texture_name),
          width_(width),
          height_(height)
    {
    }

    ~SpriteCommand() override
    {
        std::cout << "destroy SpriteCommand for " << texture_name_ << '\n';
    }

    void execute() const override
    {
        std::cout << "draw sprite " << texture_name_
                  << " covering " << estimated_pixels() << " pixels\n";
    }

    int estimated_pixels() const override
    {
        return width_ * height_;
    }

private:
    const char* texture_name_;
    int width_;
    int height_;
};

void submit_command(const DrawCommand& command)
{
    command.execute();
    std::cout << "estimated pixel work: " << command.estimated_pixels() << '\n';
}

class CppPlayer
{
public:
    explicit CppPlayer(std::string name)
        : name_(std::move(name))
    {
        std::cout << "construct player " << name_ << '\n';
    }

    CppPlayer(const CppPlayer& other)
        : name_(other.name_),
          health_(other.health_)
    {
        std::cout << "copy player " << other.name_ << " into " << name_ << '\n';
    }

    ~CppPlayer()
    {
        std::cout << "destroy player " << name_ << '\n';
    }

    void rename(std::string name)
    {
        name_ = std::move(name);
    }

    void damage(int amount)
    {
        health_ = std::max(0, health_ - amount);
    }

    void print(const char* label) const
    {
        std::cout << label << ": " << name_ << " health " << health_ << '\n';
    }

private:
    std::string name_;
    int health_{100};
};

void rename_copy(CppPlayer player)
{
    player.rename("copy parameter");
    player.damage(20);
    player.print("inside rename_copy");
}

void rename_reference(CppPlayer& player)
{
    player.rename("same object through reference");
    player.damage(20);
}

void run_class_basics_substep()
{
    std::cout << "\n8.1 Class basics and member initialization\n";

    Counter draw_calls{"draw calls", 0};
    draw_calls.print();

    draw_calls.increment();
    draw_calls.add(4);
    draw_calls.print();

    const Counter submitted{"submitted frames", 2};
    submitted.print();
    std::cout << "submitted value read through const object: " << submitted.value() << '\n';

    // This does not compile: increment is not a const member function.
    // submitted.increment();

    std::cout << "private data can only be changed through the public member functions\n";
}

void run_constructors_destructors_substep()
{
    std::cout << "\n8.2 Constructors and destructors in classes\n";

    {
        ScopedOperation operation{"copy pass"};
        operation.run();
        std::cout << "leaving operation scope\n";
    }

    std::cout << "operation scope has ended\n";
}

void run_encapsulation_invariants_substep()
{
    std::cout << "\n8.3 Encapsulation and invariants\n";

    Health health{100};
    health.print("initial health");

    health.damage(30);
    health.print("after damage");

    health.damage(500);
    health.print("after excessive damage");

    health.heal(50);
    health.print("after heal");

    health.heal(500);
    health.print("after excessive heal");

    health.damage(-10);
    health.heal(-10);
    health.print("after invalid negative operations");

    // These do not compile because the data is private:
    // health.current_ = -100;
    // health.maximum_ = 0;

    std::cout << "public methods keep health between 0 and maximum\n";
}

void run_struct_vs_class_substep()
{
    std::cout << "\n8.4 struct vs class in C++\n";

    PlainPoint plain{1, 2};
    plain.x = 10;
    std::cout << "plain struct point: (" << plain.x << ", " << plain.y << ")\n";

    ExplicitPublicPoint explicit_public{3, 4};
    explicit_public.x = 30;
    std::cout << "explicit public class point: (" << explicit_public.x << ", " << explicit_public.y << ")\n";

    DefaultPrivatePoint default_private{5, 6};
    default_private.print("default private class point");

    // This does not compile: class members are private by default.
    // default_private.x = 50;

    std::cout << "struct defaults to public; class defaults to private\n";
}

void run_inheritance_virtual_functions_substep()
{
    std::cout << "\n8.5 Inheritance and virtual functions\n";

    ClearCommand clear{"dark gray"};
    SpriteCommand sprite{"player.png", 64, 96};

    submit_command(clear);
    submit_command(sprite);

    std::vector<std::unique_ptr<DrawCommand>> frame_commands;
    frame_commands.push_back(std::make_unique<ClearCommand>("black"));
    frame_commands.push_back(std::make_unique<SpriteCommand>("enemy.png", 48, 48));
    frame_commands.push_back(std::make_unique<SpriteCommand>("hud.png", 320, 40));

    int total_pixels = 0;
    for (const std::unique_ptr<DrawCommand>& command : frame_commands)
    {
        command->execute();
        total_pixels += command->estimated_pixels();
    }

    std::cout << "total estimated pixel work: " << total_pixels << '\n';
    std::cout << "base references and pointers call the derived override through the virtual table\n";
    std::cout << "when frame_commands is destroyed, the virtual base destructor lets derived cleanup run first\n";
}

void run_differences_from_csharp_classes_substep()
{
    std::cout << "\n8.6 Differences from C# classes\n";

    CppPlayer player{"original"};
    CppPlayer copy = player;

    copy.rename("independent copy");
    copy.damage(25);

    player.print("original after copy was changed");
    copy.print("copy after its own change");

    rename_copy(player);
    player.print("original after pass by value");

    rename_reference(player);
    player.print("original after pass by reference");

    std::unique_ptr<CppPlayer> owned_player = std::make_unique<CppPlayer>("owned on heap");
    CppPlayer* observing_pointer = owned_player.get();
    observing_pointer->damage(10);
    owned_player->print("heap object through owner");

    std::cout << "plain C++ class variables are objects, not managed references\n";
    std::cout << "use references or pointers when you want aliasing or dynamic lifetime\n";
    std::cout << "local objects and smart pointer owned objects are destroyed deterministically\n";
}

void run_classes_demo()
{
    std::cout << "\nClasses demo\n";
    // run_class_basics_substep();
    // run_constructors_destructors_substep();
    // run_encapsulation_invariants_substep();
    // run_struct_vs_class_substep();
    // run_inheritance_virtual_functions_substep();
    run_differences_from_csharp_classes_substep();
}
