#include <iostream>
#include "product.h"

int main(int argc, char *argv[]) {
    std::cout << "Hello, World!" << std::endl;

#if IOT_PLATFORM == AWS_IOT
    AwsProduct aws_product;
    aws_product.OnInit();
#endif
    return 0; 
}