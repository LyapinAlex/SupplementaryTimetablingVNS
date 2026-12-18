add_library(school_timetable_core STATIC
  school_timetable/construction/detail/candidate_levels.cpp
  school_timetable/construction/detail/compaction.cpp
  school_timetable/construction/detail/initialization.cpp
  school_timetable/construction/detail/resources.cpp
  school_timetable/construction/detail/selection.cpp
  school_timetable/construction/formation.cpp
  school_timetable/construction/greedy.cpp
  school_timetable/construction/rebuild_scope.cpp
  school_timetable/diagnostics/vnd_logger.cpp
  school_timetable/management/management_flow.cpp
  school_timetable/management/min_cost_flow.cpp
  school_timetable/metaheuristics/potential.cpp
  school_timetable/metaheuristics/detail/potential_context.cpp
  school_timetable/metaheuristics/detail/potential_resources.cpp
  school_timetable/metaheuristics/shake.cpp
  school_timetable/metaheuristics/vnd.cpp
  school_timetable/metaheuristics/vns.cpp
  school_timetable/metaheuristics/solution_distance.cpp
  school_timetable/model/solution.cpp
  school_timetable/neighborhoods/detail/rebuild.cpp
  school_timetable/neighborhoods/ncr.cpp
  school_timetable/neighborhoods/ntcr.cpp
  school_timetable/neighborhoods/ntd.cpp
  school_timetable/neighborhoods/ntr.cpp
  school_timetable/preprocessing/greedy_candidates.cpp
  school_timetable/preprocessing/time_pairs.cpp
  school_timetable/validation/feasibility.cpp
)
set_target_properties(school_timetable_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(school_timetable_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
school_timetable_enable_msvc_debug_info(school_timetable_core)

# Mirror modules in Visual Studio's Solution Explorer.
file(GLOB_RECURSE core_headers CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/school_timetable/*.hpp")
target_sources(school_timetable_core PRIVATE ${core_headers})
get_target_property(core_sources school_timetable_core SOURCES)
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${core_sources})
