check_include_file_cxx(stdint.h HAVE_STDINT_H)
if(HAVE_STDINT_H)
    add_definitions(-DHAVE_STDINT_H)
endif()

set(examples_as_tests_sources)
if(${ENABLE_EXAMPLES})
    set(examples_as_tests_sources
        #test/aqua-sim-tg-examples-test-suite.cc
        )
endif()
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wno-reorder")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wno-unused-result")

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
	  set(AQUA_SIM_ENABLE_TAP ON)
else()
	  set(AQUA_SIM_ENABLE_TAP OFF)
endif()
message(STATUS "aqua-sim-tg: AQUA_SIM_ENABLE_TAP = ${AQUA_SIM_ENABLE_TAP}")

set(AQUA_SIM_TG_SOURCES
	model/rl/aqua-sim-rl-bridge.cc
	model/dr-dlma/dr-dlma-header.cc
	model/dr-dlma/aqua-sim-mac-dr-slotted.cc
	model/dr-dlma/aqua-sim-mac-dr-dlma.cc
	model/dr-dlma/aqua-sim-mac-dr-ap.cc
	model/dr-dlma/aqua-sim-mac-dr-tdma.cc
	model/dr-dlma/aqua-sim-mac-dr-aloha.cc

	helper/aqua-sim-helper.cc
	helper/named-data-helper.cc
	helper/on-off-nd-helper.cc
	helper/aqua-sim-traffic-gen-helper.cc
	helper/aqua-sim-socket-helper.cc

	model/ndn/named-data.cc
	model/ndn/named-data-header.cc
	model/ndn/name-discovery.cc
	model/ndn/pit.cc
	model/ndn/fib.cc
	model/ndn/content-storage.cc
	model/ndn/cs-fifo.cc
	model/ndn/cs-lru.cc
	model/ndn/cs-random.cc
	model/ndn/onoff-nd-application.cc

	model/aqua-sim-node.cc
	model/aqua-sim-net-device.cc
	model/aqua-sim-address.cc
	model/aqua-sim-header.cc
	model/aqua-sim-trailer.cc
	model/aqua-sim-header-mac.cc
	model/aqua-sim-header-transport.cc
	model/aqua-sim-header-routing.cc
	model/aqua-sim-socket.cc
	model/aqua-sim-socket-factory.cc
	model/aqua-sim-socket-address.cc
	model/aqua-sim-transport.cc
	model/aqua-sim-routing.cc
	model/aqua-sim-routing-static.cc
	model/aqua-sim-routing-dynamic.cc
	model/aqua-sim-routing-flooding.cc
	model/aqua-sim-routing-buffer.cc
	model/aqua-sim-routing-ddos.cc
	model/aqua-sim-routing-vbf.cc
	model/aqua-sim-routing-hhvbf.cc
	model/aqua-sim-routing-dbr.cc
	model/aqua-sim-routing-dummy.cc
	model/aqua-sim-routing-ddbr.cc
	model/aqua-sim-routing-vbva.cc
	model/aqua-sim-mac.cc
	model/aqua-sim-mac-aloha.cc
	model/aqua-sim-mac-aloha-pure.cc
	model/aqua-sim-mac-TDMA.cc
	model/aqua-sim-mac-broadcast.cc
	model/aqua-sim-mac-phy-fama.cc
	model/aqua-sim-mac-fama.cc
	model/aqua-sim-mac-copemac.cc
	model/aqua-sim-mac-goal.cc
	model/aqua-sim-mac-sfama.cc
	model/aqua-sim-mac-uwan.cc
	model/aqua-sim-mac-broadcast-cluster.cc
	model/aqua-sim-mac-contrast.cc
	model/aqua-sim-mac-pmac.cc
	model/aqua-sim-mac-pmac-n.cc
	model/aqua-sim-rmac.cc
	model/aqua-sim-rmac-buffer.cc
	model/aqua-sim-tmac.cc
	model/aqua-sim-phy.cc
	model/aqua-sim-phy-cmn.cc
	model/aqua-sim-phy-FDM.cc
	model/aqua-sim-sinr-checker.cc
	model/aqua-sim-energy-model.cc
	model/aqua-sim-channel.cc
	model/aqua-sim-propagation.cc
	model/aqua-sim-propagation-range.cc
	model/aqua-sim-propagation-simple.cc
	model/aqua-sim-propagation-bellhop.cc
	model/aqua-sim-propagation-bellhop3D.cc
	model/aqua-sim-signal-cache.cc
	model/aqua-sim-mobility-kinematic.cc
	model/aqua-sim-mobility-rwp.cc
	model/aqua-sim-mobility-pattern.cc
	model/aqua-sim-modulation.cc
	model/aqua-sim-modulation-ofdm.cc
	model/aqua-sim-noise-generator.cc
	model/aqua-sim-synchronization.cc
	model/aqua-sim-localization.cc
	model/aqua-sim-attack-model.cc
	model/aqua-sim-trace-reader.cc
	model/aqua-sim-traffic-gen.cc
	model/lib/svm.cpp
	model/aqua-sim-hash-table.cc
	model/aqua-sim-pt-tag.cc
	model/Logger.cpp
)

if(AQUA_SIM_ENABLE_TAP)
	list(APPEND AQUA_SIM_TG_SOURCES
		helper/aqua-sim-tap-bridge-helper.cc
		model/aqua-sim-tap-bridge.cc
	)
	add_definitions(-DAQUA_SIM_ENABLE_TAP)
endif()

set(AQUA_SIM_TG_HEADERS
	model/rl/aqua-sim-rl-bridge.h
	model/dr-dlma/dr-dlma-header.h
	model/dr-dlma/aqua-sim-mac-dr-slotted.h
	model/dr-dlma/aqua-sim-mac-dr-dlma.h
	model/dr-dlma/aqua-sim-mac-dr-ap.h
	model/dr-dlma/aqua-sim-mac-dr-tdma.h
	model/dr-dlma/aqua-sim-mac-dr-aloha.h

	helper/named-data-helper.h
	helper/aqua-sim-traffic-gen-helper.h
	helper/aqua-sim-socket-helper.h
	helper/aqua-sim-helper.h
	helper/on-off-nd-helper.h

	model/ndn/named-data.h
	model/ndn/named-data-header.h
	model/ndn/name-discovery.h
	model/ndn/pit.h
	model/ndn/fib.h
	model/ndn/content-storage.h
	model/ndn/cs-fifo.h
	model/ndn/cs-lru.h
	model/ndn/cs-random.h
	model/ndn/onoff-nd-application.h

	model/aqua-sim-node.h
	model/aqua-sim-net-device.h
	model/aqua-sim-address.h
	model/aqua-sim-header.h
	model/aqua-sim-trailer.h
	model/aqua-sim-header-transport.h
	model/aqua-sim-header-routing.h
	model/aqua-sim-header-mac.h
	model/aqua-sim-socket.h
	model/aqua-sim-socket-factory.h
	model/aqua-sim-socket-address.h
	model/aqua-sim-transport.h
	model/aqua-sim-routing.h
	model/aqua-sim-routing-static.h
	model/aqua-sim-routing-dynamic.h
	model/aqua-sim-routing-flooding.h
	model/aqua-sim-routing-buffer.h
	model/aqua-sim-routing-vbf.h
	model/aqua-sim-routing-hhvbf.h
	model/aqua-sim-routing-dbr.h
	model/aqua-sim-routing-dummy.h
	model/aqua-sim-routing-ddbr.h
	model/aqua-sim-routing-vbva.h
	model/aqua-sim-routing-ddos.h
	model/aqua-sim-mac.h
	model/aqua-sim-mac-aloha.h
	model/aqua-sim-mac-aloha-pure.h
	model/aqua-sim-mac-TDMA.h
	model/aqua-sim-mac-broadcast.h
	model/aqua-sim-mac-fama.h
	model/aqua-sim-mac-copemac.h
	model/aqua-sim-mac-goal.h
	model/aqua-sim-mac-sfama.h
	model/aqua-sim-mac-uwan.h
	model/aqua-sim-mac-broadcast-cluster.h
	model/aqua-sim-mac-contrast.h
	model/aqua-sim-mac-pmac.h
	model/aqua-sim-mac-pmac-n.h
	model/aqua-sim-rmac.h
	model/aqua-sim-rmac-buffer.h
	model/aqua-sim-tmac.h
	model/aqua-sim-mac-phy-fama.h
	model/aqua-sim-phy.h
	model/aqua-sim-phy-cmn.h
	model/aqua-sim-phy-FDM.h
	model/aqua-sim-sinr-checker.h
	model/aqua-sim-signal-cache.h
	model/aqua-sim-modulation.h
	model/aqua-sim-modulation-ofdm.h
	model/aqua-sim-energy-model.h
	model/aqua-sim-channel.h
	model/aqua-sim-propagation.h
	model/aqua-sim-propagation-range.h
	model/aqua-sim-propagation-simple.h
	model/aqua-sim-propagation-bellhop.h
	model/aqua-sim-propagation-bellhop3D.h
	model/aqua-sim-mobility-kinematic.h
	model/aqua-sim-mobility-rwp.h
	model/aqua-sim-mobility-pattern.h
	model/aqua-sim-noise-generator.h
	model/aqua-sim-synchronization.h
	model/aqua-sim-localization.h
	model/aqua-sim-attack-model.h
	model/aqua-sim-trace-reader.h
	model/aqua-sim-traffic-gen.h
	model/lib/svm.h
	model/aqua-sim-datastructure.h
	model/aqua-sim-hash-table.h
	model/aqua-sim-pt-tag.h
	model/Logger.h
)

if(AQUA_SIM_ENABLE_TAP)
	list(APPEND AQUA_SIM_TG_HEADERS
		helper/aqua-sim-tap-bridge-helper.h
		model/aqua-sim-tap-bridge.h
	)
endif()

build_lib(
    LIBNAME aqua-sim-tg
    SOURCE_FILES ${AQUA_SIM_TG_SOURCES}
  	HEADER_FILES ${AQUA_SIM_TG_HEADERS}
	LIBRARIES_TO_LINK ${libcore}
					${libnetwork}
					${libenergy}
					${libmobility}
					${libinternet}
    TEST_SOURCES test/aqua-sim-address-test-suite.cc
                 test/aqua-sim-aloha-test-suite.cc
                 test/aqua-sim-routing-static-test-suite.cc
				 test/aqua-sim-net-device-test-suite.cc
				#  test/aqua-sim-test-suite.cc
                 ${examples_as_tests_sources}
)
