struct Tag {
    Tag() = default;
    Tag(Tag &&) = default;
};

struct Ticket {
    int number;
    Tag tag;
};

Ticket issue(int number) {
    Ticket ticket{number, {}};
    /*[*/ticket.number += 1;
    return ticket;/*]*/
}

int main() { return issue(4).number == 5 ? 0 : 1; }
