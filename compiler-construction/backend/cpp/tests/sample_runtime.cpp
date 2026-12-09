#include <iostream>

int main() {
    int index = 0;
    int sum = 0;
    string prefix = "Sum: 3.14 = ";

    while (index < 3) {
        sum = sum + index;
        index = index + 1;
    }

    cout << prefix << sum << endl;
    if (sum == 3 && !(false && (1 == 1 / 0))) {
        cout << "OK";
    } else {
        cout << "Unexpected";
    }
    return 0;
}
