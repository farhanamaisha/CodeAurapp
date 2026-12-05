#include <iostream>
using namespace std;

int main() {
    string text = "programming";
    int count = 0;

    for (int i = 0; i < text.length(); i++) {
        char c = text[i];

        if ((c >= 'a' && c <= 'z') &&
            c != 'a' && c != 'e' && c != 'i' &&
            c != 'o' && c != 'u') {
            count++;
        }
    }

    cout << count;

    return 0;
}
