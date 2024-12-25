#pragma once

#include "date_time.h"
#include<stdlib.h>
#include<sys/time.h>

class TimeUUID{

public:

static std::string generateUUID(){
    uint64_t now = GetSystemTick();
    tm *t = GetSystemLocalTime(now);
    char buffer[32] = {0};
    // snprintf(buffer, sizeof(buffer), "%02d%02d%02d_%02d%02d%02d",
    //              t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);

    // xcy add. 改成下面这样了。
    snprintf(buffer, sizeof(buffer), "%02d%02d%02d%02d%02d%02d",
                 t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);

    return buffer;
};

static std::string generateRandUUID(){
    struct timeval tv0;
	gettimeofday(&tv0, NULL);
	time_t t0 = (time_t)tv0.tv_sec;
	struct tm *tm0 = gmtime(&t0);
	// 00000000-yyyy-mmmm-dddd-hhhhhhnnnnnn
	srand((unsigned int)tv0.tv_usec/100);
    char buffer[33] = {0};
    sprintf(buffer,"%04x%02x%02x%04x%06x%06x%02x%02x%02x",
		(int)tm0->tm_year+1900, (int)tm0->tm_mon, (int)tm0->tm_mday, 0,
		(int)tv0.tv_sec, (int)tv0.tv_usec, rand()%255, rand()%255, rand()%255);

    return buffer;
};

}; // namespace TimeUUID
