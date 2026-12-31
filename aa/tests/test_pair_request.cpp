#include "../src/plugin/aa_pair_request.h"
#include <cassert>
#include <climits>
#include <cstdio>
int main() {
    AaPairRequest r={0,0};
    assert(r.tick(0,0,1)==AaPairRequest::NONE);
    r.begin(100);assert(r.waiting);
    assert(r.tick(1,0,101)==AaPairRequest::WAIT && r.waiting);
    assert(r.tick(0,0,400)==AaPairRequest::START && !r.waiting);
    assert(r.tick(0,0,401)==AaPairRequest::NONE);
    r.begin(0);assert(r.tick(1,0,44999)==AaPairRequest::WAIT);
    assert(r.tick(1,0,45000)==AaPairRequest::TIMEOUT && !r.waiting);
    r.begin(0);assert(r.tick(0,1,1)==AaPairRequest::RESTART && !r.waiting);
    r.begin(1);r.cancel();assert(r.tick(0,0,2)==AaPairRequest::NONE);
    r.begin(ULONG_MAX-100);assert(r.tick(1,0,100)==AaPairRequest::WAIT);
    assert(r.tick(0,0,101)==AaPairRequest::START);
    std::puts("Pair reservation, wait, one-shot launch, cancellation, timeout, unsafe route and timer wrap PASS");
}
