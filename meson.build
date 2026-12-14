project(
  'islé',
  'cpp',
  version: '0.2',
  meson_version: '>= 1.12.0',
  default_options: ['cpp_std=c++26', 'warning_level=2', 'werror=true'],
)

shared_module(
  'islé',
  ['src/main.cpp', 'src/theme.cpp'],
  dependencies: dependency('hyprland', include_type: 'system'),
  cpp_args: ['-Wno-return-type-c-linkage'],
)
