import js from "@eslint/js";

export default [
	{
		ignores: [
			"lib/**",
			"desktop/build/**",
			"desktop/.cache/**",
			"desktop/dist/**",
			"src/lib/readability/**",
			"src/lib/mhtml-to-html/**"
		]
	},
	js.configs.recommended,
	{
		languageOptions: {
			ecmaVersion: 2025,
			sourceType: "module",
			globals: {
				console: "readonly",
			}
		},
		rules: {
			"indent": [
				"error",
				"tab",
				{
					"SwitchCase": 1
				}
			],
			"linebreak-style": [
				"error",
				"unix"
			],
			"quotes": [
				"error",
				"double"
			],
			"semi": [
				"error",
				"always"
			],
			"no-console": [
				"warn"
			],
			"no-empty": [
				"error",
				{
					"allowEmptyCatch": true
				}
			]
		}
	},
	{
		files: ["desktop/**/*.cjs"],
		languageOptions: {
			sourceType: "commonjs",
			globals: {
				__dirname: "readonly",
				process: "readonly",
			}
		}
	},
	{
		files: ["desktop/capture.js"],
		languageOptions: {
			globals: {
				CAPTURE_TOKEN: "readonly",
				CAPTURE_OPTIONS: "readonly",
				QWebChannel: "readonly",
				qt: "readonly",
				singlefile: "readonly",
				Headers: "readonly",
				atob: "readonly"
			}
		}
	},
	{
		files: ["test/**"],
		languageOptions: {
			globals: {
				Headers: "readonly"
			}
		}
	}
];
