glib_deps = dependency('glib-2.0')
util_lib = cc.find_library('util')

test_sources = [
    'tests.c',
    '../src/baud.c'
]

test_exe = executable(
    'gtkterm_tests',
    test_sources,
    include_directories : include_directories('../src'),
    dependencies : [
        glib_deps,
        config,
        util_lib
    ],
    install : false
)

test('GTKTerm regression tests', test_exe)
