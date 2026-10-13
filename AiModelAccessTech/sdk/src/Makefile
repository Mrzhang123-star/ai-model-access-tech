main:main.cc util/logger.cc deepseekprovider.cc chatgptprovider.cc geminiprovider.cc ollamallmprovider.cc chatSDK.cc datamanager.cc llmmanager.cc sessionmanager.cc
	g++ -o $@ $^ -std=c++17 -lspdlog -lpthread -lfmt -ljsoncpp -lcpp-httplib -lssl -lcrypto -lsqlite3 -g
.PHONY:clean
clean:
	rm -f main