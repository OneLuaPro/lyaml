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
