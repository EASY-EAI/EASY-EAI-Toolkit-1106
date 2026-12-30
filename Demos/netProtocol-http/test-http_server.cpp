#include "httplib.h"
#include <iostream>
using namespace httplib;
using namespace std;

int main(void)
{
    Server svr;

    svr.Post("/test",  [](const Request &req, Response &res) {
        cout << "------ Test ------" << endl;
        auto strJSON = req.body;
        cout  << "========= strJSON: \n" << strJSON << endl;

        res.set_content("done", "text/plain");
    });

    return svr.listen("0.0.0.0", 50000) ? 0 : 1;
}

