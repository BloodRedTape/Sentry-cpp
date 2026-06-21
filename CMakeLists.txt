cmake_minimum_required (VERSION 3.8)

project ("Sentry-Cpp")

add_library(SentryCpp
	"./sources/model.cpp"
	"./sources/net/client.cpp"
	"./sources/client.cpp"
)

if(CMAKE_OPENPANEL_USE_BOOST)
	target_sources(SentryCpp PRIVATE "./sources/net/boost.cpp")

	find_package(Boost REQUIRED)
	find_package(OpenSSL REQUIRED)

	target_link_directories(SentryCpp PUBLIC ${Boost_LIBRARY_DIR_RELEASE})
	target_include_directories(SentryCpp PUBLIC ${OPENSSL_INCLUDE_DIR} PUBLIC ${Boost_INCLUDE_DIR})
	target_link_libraries(SentryCpp PUBLIC ${OPENSSL_LIBRARIES} PUBLIC ${Boost_LIBRARIES})
endif()

find_package(Threads REQUIRED)
target_link_libraries(SentryCpp PUBLIC Threads::Threads)

target_include_directories(SentryCpp PUBLIC "./include")
target_compile_features(SentryCpp PRIVATE cxx_std_17)
