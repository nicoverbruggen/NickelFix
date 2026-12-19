#pragma once
namespace nfx {
// Thread-local scope: unrelated requests on other threads remain untouched.
class PricePause {
public:
    explicit PricePause(unsigned &depth) : depth_(depth), saved_(depth) { depth_ = 0; }
    ~PricePause() { depth_ = saved_; }
    PricePause(const PricePause &) = delete;
    PricePause &operator=(const PricePause &) = delete;
private:
    unsigned &depth_;
    unsigned saved_;
};
class PriceScope {
public:
    explicit PriceScope(unsigned &depth) : depth_(depth) { ++depth_; }
    ~PriceScope() { --depth_; }
    PriceScope(const PriceScope &) = delete;
    PriceScope &operator=(const PriceScope &) = delete;
private:
    unsigned &depth_;
};
}
