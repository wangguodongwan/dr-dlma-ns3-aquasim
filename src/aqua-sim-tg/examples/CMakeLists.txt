set(aqua_sim_examples
    aqua-sim-test-aloha
    aqua-sim-test-goalmac
    aqua-sim-test-tdma
)
foreach(
  example
  ${aqua_sim_examples}
)
  build_lib_example(
    NAME ${example}
    SOURCE_FILES ${example}.cc
    LIBRARIES_TO_LINK
      ${libinternet}
      ${libmobility}
      ${libapplications}
      ${libaqua-sim-tg}
  )
endforeach()
