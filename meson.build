project('minesweeper', 'cpp', default_options: ['c_std=c23', 'cpp_std=c++26'])

sdl = dependency('sdl3', required: host_machine.system() != 'windows')

extra_link_args = []

subdir('src')

prog = executable(
    'minesweeper',
    sources,
    dependencies: sdl,
    link_args: extra_link_args,
    install: true,
)
