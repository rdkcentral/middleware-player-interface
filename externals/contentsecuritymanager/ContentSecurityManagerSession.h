/*
 * If not stated otherwise in this file or this component's license file the
 * following copyright and licenses apply:
 *
 * Copyright 2025 RDK Management
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
*/

/**
 * @file ContentSecurityManagerSession.h
 * @brief Class to Represents an contentsecurity manager session
 */

#ifndef __CONTENT_SECURITY_MANAGER_SESSION_H__
#define __CONTENT_SECURITY_MANAGER_SESSION_H__

#include <mutex>
#include <sys/time.h>
#include <atomic>
#include <memory>
#include <sstream>
#include <cstdint>
#include <string>
#include <utility>

#define CONTENT_SECURITY_MGR_INVALID_SESSION_ID (-1)

class ContentSecurityManager;

/**
 * @brief Content-protection ID retaining its original JSON representation.
 */
class ContentSecurityManagerSessionId
{
public:
	/** @brief Retain numeric IDs accepted by legacy callers. */
	ContentSecurityManagerSessionId(int64_t value =
		CONTENT_SECURITY_MGR_INVALID_SESSION_ID)
		: mValue(std::to_string(value)), mNumber(value), mIsString(false) {}

	/** @brief Preserve an opaque ID returned by a string-based API. */
	explicit ContentSecurityManagerSessionId(std::string value)
		: mValue(std::move(value)), mNumber(0), mIsString(true) {}

	/** @brief Whether the backend supplied a string rather than a number. */
	bool IsString() const { return mIsString; }
	/** @brief Numeric value, for use only when IsString() is false. */
	int64_t Number() const { return mNumber; }
	/** @brief Lossless text representation for logging and string APIs. */
	const std::string& String() const { return mValue; }
	/** @brief Read either supported JSON type without coercing other types. */
	template<typename JsonValue>
	static ContentSecurityManagerSessionId FromJson(const JsonValue& value)
	{
		using JsonType = typename JsonValue::type;
		if (value.Content() == JsonType::STRING)
		{
			return ContentSecurityManagerSessionId(value.String());
		}
		if (value.Content() == JsonType::NUMBER)
		{
			return ContentSecurityManagerSessionId(value.Number());
		}
		return ContentSecurityManagerSessionId();
	}
	/** @brief Write the original JSON type without numeric string guessing. */
	template<typename JsonValue>
	void ToJson(JsonValue& value) const
	{
		if (mIsString)
		{
			value = mValue;
		}
		else
		{
			value = mNumber;
		}
	}
	/** @brief Reject individual-session values reserved for invalid/close-all. */
	bool IsValid() const
	{
		return mIsString ? (!mValue.empty() && mValue != "0" &&
			mValue.front() != '-') : mNumber > 0;
	}
	/** @brief Keep numeric and string IDs distinct in the ownership registry. */
	bool operator<(const ContentSecurityManagerSessionId& other) const
	{
		return mIsString != other.mIsString ? mIsString < other.mIsString :
			mValue < other.mValue;
	}
	/** @brief Compare both the ID and its protocol representation. */
	bool operator==(const ContentSecurityManagerSessionId& other) const
	{
		return mIsString == other.mIsString && mValue == other.mValue;
	}
	/** @brief Format an ID without changing its protocol representation. */
	friend std::ostream& operator<<(std::ostream& stream,
		const ContentSecurityManagerSessionId& value)
	{
		return stream << value.String();
	}

private:
	std::string mValue;
	int64_t mNumber;
	bool mIsString;
};

/**
 * @brief Represents an player sec manager session, 
 * Sessions are automatically closed there are no ContentSecurityManagerSession objects that reference it*/
class ContentSecurityManagerSession
{
	/* The coupling between ContentSecurityManager & ContentSecurityManagerSession is not ideal from an architecture standpoint but
	 * it minimises changes to existing ContentSecurityManager code:
	 * ~SessionManager() calls ContentSecurityManager::ReleaseSession()
	 * ContentSecurityManager::acquireLicence() creates instances of ContentSecurityManagerSession*/
	friend ContentSecurityManager;
private:
	/**
	 * @brief Responsible for closing the corresponding sec manager sessions when it is no longer used
	 */
	class SessionManager
	{
		private:
		ContentSecurityManagerSessionId mID;	//set once undermutex in constructor
		std::atomic<std::size_t> mInputSummaryHash;	//can be changed by setInputSummaryHash
		SessionManager(ContentSecurityManagerSessionId sessionID, std::size_t inputSummaryHash);

		public:
		/**
		 * @fn getInstance
		 * @brief
		 * Get a shared pointer to an object corresponding to the sessionID, creating a new one if required
		*/
		static std::shared_ptr<ContentSecurityManagerSession::SessionManager> getInstance(const ContentSecurityManagerSessionId& sessionID, std::size_t inputSummaryHash);

		ContentSecurityManagerSessionId getID(){return mID;}
		std::size_t getInputSummaryHash(){return mInputSummaryHash.load();}
		void setInputSummaryHash(std::size_t inputSummaryHash);

		//calls ContentSecurityManager::ReleaseSession() on mID
		~SessionManager();
	};

	std::shared_ptr<ContentSecurityManagerSession::SessionManager> mpSessionManager;
	mutable std::mutex sessionIdMutex;

public:
	/**
 	* @brief constructor for valid objects
	* this will cause ContentSecurityManager::ReleaseSession() to be called on sessionID
	* when the last ContentSecurityManagerSession, referencing is destroyed
	* this is only intended to be used in ContentSecurityManager::acquireLicence()
	* it is the responsibility of ContentSecurityManager::acquireLicence() to ensure sessionID is valid
	*/
	ContentSecurityManagerSession(const ContentSecurityManagerSessionId& sessionID, std::size_t inputSummaryHash);

	/**
 	* @brief constructor for an invalid object*/
	ContentSecurityManagerSession(): mpSessionManager(), sessionIdMutex() {};

	//allow copying, the secManager session will only be closed when all copies have gone out of scope
	ContentSecurityManagerSession(const ContentSecurityManagerSession& other): mpSessionManager(), sessionIdMutex()
	{
		std::unique_lock<std::mutex> thisLock(sessionIdMutex, std::defer_lock);
		std::unique_lock<std::mutex> otherLock(other.sessionIdMutex, std::defer_lock);
		std::lock(thisLock, otherLock);
		mpSessionManager = other.mpSessionManager;
	}
	ContentSecurityManagerSession& operator=(const ContentSecurityManagerSession& other)
	{
		if (this == &other)
                    return *this;
		std::unique_lock<std::mutex> thisLock(sessionIdMutex, std::defer_lock);
		std::unique_lock<std::mutex> otherLock(other.sessionIdMutex, std::defer_lock);
		std::lock(thisLock, otherLock);
		mpSessionManager = other.mpSessionManager;
		return *this;
	}

	/**
	 * @fn getSessionID
	 * @brief
	 * returns the session ID value for use with JSON API
	 * The returned value should not be used outside the lifetime of
	 * the ContentSecurityManagerSession on which this method is called
	 * otherwise the session may be closed before the ID can be used
	 */
	ContentSecurityManagerSessionId getSessionID(void) const;
	std::size_t getInputSummaryHash();

	bool isSessionValid(void) const
	{
		std::lock_guard<std::mutex>lock(sessionIdMutex);
		return (mpSessionManager.use_count()!=0);
	}
	void setSessionInvalid(void)
	{
		std::lock_guard<std::mutex>lock(sessionIdMutex);
		mpSessionManager.reset();
	}

	std::string ToString()
	{
		std::stringstream ss;
		ss<<"Session ";
		auto id = getSessionID();	//ID retrieved under mutex
		if(id.IsValid())
		{
			ss<<id<<" valid";
		}
		else
		{
			ss<<"invalid";
		}
		return ss.str();
	}
};

#endif /* __CONTENT_SECURITY_MANAGER_SESSION_H__ */
