#include <iostream>
#include "aws_product.h"

int main(int argc, char *argv[]) {

    AwsProduct aws_product;
    aws_product.OnInit();
    
    std::cout << "Hello, World!" << std::endl;
    return 0; 
}