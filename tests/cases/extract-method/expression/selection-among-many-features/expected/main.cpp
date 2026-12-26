#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace inventory {

struct Flags {
    unsigned fragile : 1;
    unsigned count : 7;
};

int fallbackPrice() { return 5; }

constexpr int priceOf(int weight) {
    int price = weight > 0 ? weight * 2 : fallbackPrice();
    return price;
}

static_assert(priceOf(2) == 4);

class Shelf {
    using Slot = int;
    std::vector<std::string> names_;
    Flags flags_{1, 3};

  public:
    explicit Shelf(std::vector<std::string> names) : names_(std::move(names)) {}

  private:
    static int weightAt(int slot, const std::string &name) {
        return slot * 3 + static_cast<int>(name.size());
    }

  public:
    int weightOf(const std::string &name) const {
        Slot slot = 0;
        for (const auto &candidate : names_) {
            if (candidate == name) {
                break;
            }
            ++slot;
        }
        if (slot == static_cast<Slot>(names_.size())) {
            throw std::out_of_range(name);
        }
        int weight = weightAt(slot, name);
        return weight;
    }

    unsigned count() const { return flags_.count; }

    int total() const {
        int sum = 0;
        auto add = [&sum](int value) { sum += value; };
        for (const auto &name : names_) {
            switch (name.size()) {
            case 0:
                break;
            default:
                add(priceOf(weightOf(name)));
            }
        }
        return sum;
    }
};

} // namespace inventory

int main() {
    const inventory::Shelf shelf({"ab", "cde"});
    int caught = 0;
    try {
        shelf.weightOf("zz");
    } catch (const std::out_of_range &) {
        ++caught;
    }
    return shelf.total() == 16 && caught == 1 && shelf.count() == 3 && inventory::priceOf(0) == 5 ? 0 : 1;
}
