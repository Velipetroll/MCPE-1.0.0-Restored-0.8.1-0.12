#include "rendermaterial.h"

#include <algorithm>
#include <vector>
#include "Debug/Log.h"

namespace mce
{

	RenderMaterial::RenderMaterial(Json::Value& root,std::string _parent)//, mce::RenderMaterial* _parent)
	{
		myroot = root;
		parentName = _parent;
		//parent = _parent;
	}



	void RenderMaterial::init()
	{
		std::string vertexPath = getNodeValue("vertexShader").asString();
		std::string fragmentPath = getNodeValue("fragmentShader").asString();

		std::vector<const RenderMaterial*> chain;
		for (const RenderMaterial* cur = this; cur != nullptr; cur = cur->parent)
		{
			chain.push_back(cur);
		}

		std::vector<std::string> defines;
		for (auto it = chain.rbegin(); it != chain.rend(); ++it)
		{
			Json::Value defs = (*it)->myroot.get("defines", Json::Value());
			for (auto& n : defs)
			{
				std::string d = n.asString();
				if (!d.empty() && std::find(defines.begin(), defines.end(), d) == defines.end())
				{
					defines.push_back(d);
				}
			}
		}

		//std::vector<std::string> defines = getNodeValue("defines")//getNodeValue("defines").getMemberNames();
		std::vector<std::string> vertexFields;
		Json::Value vfields = getNodeValue("vertexFields");
		for (auto& n : vfields)
		{
			vertexFields.push_back(n["field"].asString());
		}
		myShader = new Shader(fragmentPath,vertexPath,vertexFields,defines);

		for (auto it = chain.rbegin(); it != chain.rend(); ++it)
		{
			Json::Value states = (*it)->myroot.get("states", Json::Value());
			for (auto& str : states)
			{
				if (str == "InvertCulling")
				{
					cullMode = CullMode::INVERT;
				}
				else if (str == "DisableCulling")
				{
					cullMode = CullMode::DISABLED;
				}
				else if (str == "Blending")
				{
					blending = true;
				}
				else if (str == "EnableStencilTest")
				{
					stencilTest = true;
				}
				else if (str == "DisableDepthWrite")
				{
					depthWrite = false;
				}
				else if (str == "StencilWrite")
				{
					stencilWrite = true;
				}
				else if (str == "DisableAlphaWrite")
				{

				}
				else if (str == "DisableColorWrite")
				{

				}
				else if (str == "EnableAlphaToCoverage")
				{
					//?
				}
				else
				{
					LOGW("Unknown material state %s\n",str.asCString());
					assert(0);
				}
			}
		}
		Json::Value dfunc = getNodeValue("depthFunc");
		if (!dfunc.isNull())
		{
			std::string dfunc2 = dfunc.asString();
			if (dfunc2 == "LessEqual")
			{
				depthFunc = GL_LEQUAL;
			}
			else if (dfunc2 == "Less")
			{
				depthFunc = GL_LESS;
			}
			else if (dfunc2 == "Greater")
			{
				depthFunc = GL_GREATER;
			}
			else if (dfunc2 == "GreaterEqual")
			{
				depthFunc = GL_GEQUAL;
			}
			else if (dfunc2 == "Equal")
			{
				depthFunc = GL_EQUAL;
			}
			else if (dfunc2 == "NotEqual")
			{
				depthFunc = GL_NOTEQUAL;
			}
			else if (dfunc2 == "Always")
			{
				depthFunc = GL_ALWAYS;
			}
			else if (dfunc2 == "Never")
			{
				depthFunc = GL_NEVER;
			}
			else
			{
				LOGW("Unknown material depthFunc %s\n", dfunc2.c_str());
				assert(0);
			}
		}

		auto parseBlendFactor = [](const std::string& factorName, unsigned int fallback) -> unsigned int {
			if (factorName == "Zero") return GL_ZERO;
			if (factorName == "One") return GL_ONE;
			if (factorName == "SourceColor" || factorName == "SrcColor") return GL_SRC_COLOR;
			if (factorName == "OneMinusSrcColor" || factorName == "OneMinusSourceColor") return GL_ONE_MINUS_SRC_COLOR;
			if (factorName == "SourceAlpha" || factorName == "SrcAlpha") return GL_SRC_ALPHA;
			if (factorName == "OneMinusSrcAlpha" || factorName == "OneMinusSourceAlpha" || factorName == "InvertSrcAlpha") return GL_ONE_MINUS_SRC_ALPHA;
			if (factorName == "DestAlpha") return GL_DST_ALPHA;
			if (factorName == "OneMinusDestAlpha") return GL_ONE_MINUS_DST_ALPHA;
			if (factorName == "DestColor") return GL_DST_COLOR;
			if (factorName == "OneMinusDestColor") return GL_ONE_MINUS_DST_COLOR;
			return fallback;
		};
		Json::Value bsrc = getNodeValue("blendSrc");
		if (!bsrc.isNull() && bsrc.isString()) {
			blendSrc = parseBlendFactor(bsrc.asString(), blendSrc);
		}
		Json::Value bdst = getNodeValue("blendDst");
		if (!bdst.isNull() && bdst.isString()) {
			blendDst = parseBlendFactor(bdst.asString(), blendDst);
		}
	}

	Json::Value RenderMaterial::getNodeValue(const std::string & arg)
	{
		Json::Value val = myroot.get(arg, Json::Value());
		if(val.isNull() && parent)
			val = parent->getNodeValue(arg);
		return val;
	}

	void RenderMaterial::activate() const
	{
		if (depthWrite)
		{
			glDepthMask(GL_TRUE);
		}
		else
		{
			glDepthMask(GL_FALSE);
		}
		glDepthFunc(depthFunc);
		if (blending)
		{
			glEnable(GL_BLEND);
			glBlendFunc(blendSrc, blendDst);
		}
		else
		{
			glDisable(GL_BLEND);
		}

		if (cullMode == CullMode::DISABLED)
		{
			glDisable(GL_CULL_FACE);
		}
		else
		{
			glEnable(GL_CULL_FACE);
			glFrontFace(cullMode == CullMode::NORMAL ? GL_CCW : GL_CW);
		}

		myShader->activate();
	}
};