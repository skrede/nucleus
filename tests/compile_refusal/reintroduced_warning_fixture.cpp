// A private member that is never read is refused under -Werror: Clang's -Wunused-private-field once reached
// a downstream consumer as a plain warning.

namespace {

class stored_but_unread
{
public:
    explicit stored_but_unread(int seed)
            : m_seed(seed)
    {
    }

private:
    int m_seed;
};

}

int main()
{
    stored_but_unread instance(0);
    (void)instance;
    return 0;
}
