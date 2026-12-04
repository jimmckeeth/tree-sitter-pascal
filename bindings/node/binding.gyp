{
  "targets": [
    {
      "target_name": "tree_sitter_pascal_binding",
      "dependencies": [
        "<!(node -p \"require('node-addon-api').targets\"):node_addon_api_except",
      ],
      "include_dirs": [
        "../../src",
      ],
      "sources": [
        "binding.cc",
        "../../src/parser.c",
        "../../src/scanner.c",
      ],
      "cflags_c": [
        "-std=c11",
      ],
    }
  ]
}
