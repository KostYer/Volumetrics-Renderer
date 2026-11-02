#include "lambdas_demo.h"

#include <functional>
#include <iostream>
#include <vector>

namespace
{
template <typename Predicate>
void print_scores_matching(const std::vector<int>& scores, Predicate predicate)
{
    for (int score : scores)
    {
        if (predicate(score))
        {
            std::cout << "matched score: " << score << '\n';
        }
    }
}

bool is_passing_score(int score)
{
    return score >= 60;
}

std::function<int()> make_safe_value_counter()
{
    int counter = 0;
    return [counter]() mutable {
        ++counter;
        return counter;
    };
}
}

void run_lambdas_demo()
{
    std::cout << "\nLambdas demo\n";
    std::cout << "\n11.3/11.3 Lifetime problems with captured references\n";

    const std::vector<int> scores{45, 60, 72, 90};
    int passing_count = 0;

    std::cout << "reference capture used while the referenced variable is alive\n";
    print_scores_matching(scores, [&passing_count](int score) {
        if (score >= 60)
        {
            ++passing_count;
            return true;
        }

        return false;
    });

    std::cout << "passing scores counted through reference capture: " << passing_count << '\n';

    const auto safe_counter = make_safe_value_counter();
    std::cout << "safe returned value-capture counter: " << safe_counter() << '\n';

    // Bad pattern:
    // std::function<int()> make_dangling_reference_counter()
    // {
    //     int counter = 0;
    //     return [&counter]() {
    //         return ++counter;
    //     };
    // }
    //
    // The returned lambda would refer to counter after counter has been destroyed.

    std::cout << "reference capture is safe only while the referenced variable is alive\n";
    std::cout << "returning a lambda that captured a local variable by reference would dangle\n";
    std::cout << "capture by value when the lambda must outlive the local variable\n";
}
