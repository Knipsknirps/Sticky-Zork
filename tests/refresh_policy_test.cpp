#include "refresh_policy.h"

#include <cassert>

int main()
{
    RefreshPolicy policy;
    assert(policy.full_required());
    policy.completed(true);
    for (unsigned i = 0; i < 48; ++i) {
        assert(!policy.full_required());
        policy.completed(false);
    }
    assert(policy.full_required());
    policy.completed(true);
    assert(!policy.full_required());
    policy.completed(false);
    policy.failed();
    assert(policy.full_required());
}
