// Build for this machine with:  caspian build-native .
#include "caspian_backend.hpp"

int main()
{
    caspian::Backend backend;
    backend.method("primes", [](const QJsonArray &args) {
        const int limit = args.at(0).toInt();
        if (limit < 0 || limit > 5000000)
            throw std::runtime_error("limit must be between 0 and 5000000");
        int count = 0;
        for (int n = 2; n <= limit; ++n) {
            bool prime = true;
            for (int d = 2; prime && d * d <= n; ++d)
                prime = n % d != 0;
            count += prime;
        }
        return QJsonValue(count);
    });
    return backend.run();
}
