-- spec/lyaml_spec.lua
local lyaml = require("lyaml")

describe("lyaml comprehensive test suite for OneLuaPro", function()

  -- ===========================================================================
  -- 1. YAML PARSING (load)
  -- ===========================================================================
  describe("YAML parsing (load)", function()
    
    it("should correctly load simple key-value pairs", function()
      local data = lyaml.load("project: OneLuaPro\nstatus: running")
      assert.is_table(data)
      assert.are.equal("OneLuaPro", data.project)
      assert.are.equal("running", data.status)
    end)

    it("should correctly parse arrays and inline lists", function()
      local data = lyaml.load("features:\n  - static\n  - fast\ninline: [1, 2, 3]")
      assert.is_table(data.features)
      assert.are.equal("static", data.features[1])
      assert.are.equal("fast", data.features[2])
      assert.is_table(data.inline)
      assert.are.equal(1, data.inline[1])
      assert.are.equal(3, data.inline[3])
    end)

    it("should properly convert types like booleans, numbers, and nulls", function()
      local data = lyaml.load("version: 5.5\nactive: true\ncounter: -42\nempty_val: null")
      assert.are.equal(5.5, data.version)
      assert.are.equal(true, data.active)
      assert.are.equal(-42, data.counter)
      assert.is_table(data.empty_val) 
    end)

    it("should correctly handle deeply nested structures", function()
      local yaml_str = [[
app:
  config:
    network:
      ip: "192.168.1.1"
      ports:
        - 80
        - 443
      ]]
      local data = lyaml.load(yaml_str)
      assert.is_table(data.app.config.network)
      assert.are.equal("192.168.1.1", data.app.config.network.ip)
      assert.are.equal(443, data.app.config.network.ports[2])
    end)

    it("should handle multiline strings (literal and folded blocks)", function()
      local yaml_str = [[
literal_block: |
  Line 1
  Line 2
folded_block: >
  Word 1
  Word 2
      ]]
      local data = lyaml.load(yaml_str)
      assert.are.equal("Line 1\nLine 2\n", data.literal_block)
      assert.are.equal("Word 1 Word 2\n    ", data.folded_block)
    end)

    it("should resolve YAML anchors and aliases (* and &)", function()
      local yaml_str = [[
default_settings: &defaults
  timeout: 30
  retries: 3
production:
  <<: *defaults
  timeout: 60
      ]]
      local data = lyaml.load(yaml_str)
      assert.are.equal(3, data.production.retries) -- inherited
      assert.are.equal(60, data.production.timeout) -- overridden
    end)

    it("should throw a controlled exception on invalid syntax", function()
      assert.has_error(function()
        lyaml.load("error: : invalid mapping syntax : directly")
      end)
    end)

    it("should report the position of a syntax error", function()
      local function message(text)
        local ok, err = pcall(lyaml.load, text)
        assert.is_false(ok)
        return err
      end
      assert.are.equal("2:4: found character that cannot start any token, "
        .. "while scanning for the next token at 2:4", message("a: 1\nb: @\n"))
      assert.are.equal("3:1: found unexpected end of stream, "
        .. "while scanning a quoted scalar at 1:4", message('a: "b\nc: 1\n'))
      assert.are.equal("2:1: found duplicate %YAML directive",
        message("%YAML 1.1\n%YAML 1.1\n---"))
    end)

    it("should merge only a plain << key", function()
      assert.are.same({ x = 1, y = 2 }, lyaml.load("<<: {x: 1}\ny: 2"))
      assert.are.same({ ["<<"] = { x = 1 }, y = 2 },
        lyaml.load("'<<': {x: 1}\ny: 2"))
    end)

    it("should load strings with NUL bytes completely", function()
      assert.are.equal("a\0b", lyaml.load('"a\\0b"'))
      local data = lyaml.load('{"k\\0a": 1, "k\\0b": 2}')
      assert.are.same({ ["k\0a"] = 1, ["k\0b"] = 2 }, data)
    end)
  end)

  -- ===========================================================================
  -- 2. YAML GENERATION (dump)
  -- ===========================================================================
  describe("YAML generation (dump)", function()
    
    it("should convert a complex Lua table into a valid YAML string", function()
      local payload = {
        {
          compiler = "IntelLLVM",
          flags = { "/MT", "/O2" },
          meta = { optimized = true }
        }
      }
      local yaml_str = lyaml.dump(payload)
      
      assert.is_string(yaml_str)
      assert.is_true(string.find(yaml_str, "compiler: IntelLLVM") ~= nil)
      assert.is_true(string.find(yaml_str, "%- /MT") ~= nil)
      assert.is_true(string.find(yaml_str, "optimized: true") ~= nil)
    end)

    it("should generate proper YAML that can be successfully re-parsed", function()
      local original = { { title = "Roundtrip", value = 99 } }
      local dumped = lyaml.dump(original)
      local parsed = lyaml.load(dumped)
      
      assert.is_table(parsed)
      assert.are.equal("Roundtrip", parsed.title)
      assert.are.equal(99, parsed.value)
    end)

    it("should keep NUL bytes in a round trip", function()
      local original = { "\0", "a\0b", "a\0" }
      assert.are.same(original, lyaml.load(lyaml.dump({ original })))
    end)

    it("should keep the key << in a round trip", function()
      local original = { ["<<"] = { a = 1 }, b = "<<" }
      assert.are.same(original, lyaml.load(lyaml.dump({ original })))
    end)

    it("should keep the key false in a round trip", function()
      local original = { [false] = 1, a = 2 }
      assert.are.same(original, lyaml.load(lyaml.dump({ original })))
    end)

    it("should write anchors in every document", function()
      local value = { "a" }
      local text = lyaml.dump({ value, { value, value } },
        { anchors = { A = value } })
      assert.are.same({ { "a" }, { { "a" }, { "a" } } },
        lyaml.load(text, { all = true }))
    end)

    it("should raise an error for strings that are not valid UTF-8", function()
      local message = "invalid SCALAR event: not valid UTF-8, or out of memory"
      assert.has_error(function() lyaml.dump({ "\255" }) end, message)
      assert.has_error(function()
        lyaml.dump({ { "a", { b = "\255" }, "c" }, "d" })
      end, message)
      assert.has_error(function() lyaml.dump({ { ["\255"] = 1 } }) end, message)
    end)

    it("should raise an error for invalid anchor names", function()
      local value = { "a" }
      assert.has_error(function()
        lyaml.dump({ { value, value } }, { ["not valid"] = value })
      end, "anchor value must contain alphanumerical characters only")
    end)

    it("should still work after a failed dump", function()
      for _ = 1, 100 do
        assert.is_false(pcall(lyaml.dump, { "\255" }))
      end
      collectgarbage()
      assert.are.equal("--- ok\n...\n", lyaml.dump({ "ok" }))
    end)
  end)

  -- ===========================================================================
  -- 3. METADATA & ROBUSTNESS
  -- ===========================================================================
  describe("Metadata & Robustness", function()
    
    it("should expose the correct extension version string", function()
      assert.is_string(lyaml._VERSION)
      assert.matches("yaml 6.2.9", lyaml._VERSION)
    end)

    it("should safely handle empty inputs without crashing", function()
      local data_empty = lyaml.load("")
      local data_spaces = lyaml.load("   \n   ")
      assert.is_nil(data_empty)
      assert.is_nil(data_spaces)
    end)
  end)

end)
